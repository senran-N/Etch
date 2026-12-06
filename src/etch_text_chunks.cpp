#include "etch_internal.h"

#include <algorithm>
#include <atomic>
#include <new>

namespace etch {
struct TextChunkNode {
    TextChunkNode* left;
    TextChunkNode* right;
    uint32_t refs;
    uint32_t bytes;
    uint32_t breaks;
    uint32_t height;
};

struct TextChunkBorrow {
    TextChunkBorrow* next;
    uint32_t first;
    uint32_t length;
};

struct TextChunkLineIndex {
    uint32_t* starts;
    uint32_t capacity;
    uint32_t idle_edits;
    std::atomic<uint32_t> reads;
};

struct TextChunkStore {
    TextChunkNode* root;
    uint64_t identity;
    uint64_t revision;
    TextChunkNode* free_branches;
    uint32_t free_branch_count;
    mutable TextChunkBorrow* borrowed;
    mutable TextChunkBorrow** borrow_slots;
    mutable uint32_t borrow_cap;
    mutable uint32_t borrow_count;
    mutable TextChunkLineIndex line_index;
};

namespace {
struct TextChunkLineCursor {
    uint64_t identity;
    uint64_t revision;
    const TextChunkNode* leaf;
    uint32_t first_line;
    uint32_t byte;
    uint32_t previous;
};

std::atomic<uint64_t> next_chunk_identity{1u};
thread_local TextChunkLineCursor chunk_line_cursor;

uint32_t tc_bytes(const TextChunkNode* node) noexcept { return node ? node->bytes : 0u; }
uint32_t tc_breaks(const TextChunkNode* node) noexcept { return node ? node->breaks : 0u; }
uint32_t tc_height(const TextChunkNode* node) noexcept { return node ? node->height : 0u; }

// The final counted reader builds the index. Concurrent readers can still follow the tree.
constexpr uint32_t kLineIndexReady = kTextChunkLineIndexReads + 1u;
constexpr uint32_t kLineIndexDisabled = kLineIndexReady + 1u;

const uint16_t* tc_offsets(const TextChunkNode* node) noexcept {
    return reinterpret_cast<const uint16_t*>(node + 1);
}
const char* tc_chars(const TextChunkNode* node) noexcept {
    return reinterpret_cast<const char*>(tc_offsets(node) + node->breaks);
}

TextChunkNode* tc_hold(TextChunkNode* node) noexcept {
    if (node) ++node->refs;
    return node;
}

void tc_drop(TextChunkStore& store, TextChunkNode* node) noexcept {
    if (!node || --node->refs) return;
    if (node->height > 1u) {
        tc_drop(store, node->left);
        tc_drop(store, node->right);
        if (store.free_branch_count < kTextChunkBranchCache) {
            node->left = store.free_branches;
            store.free_branches = node;
            ++store.free_branch_count;
            return;
        }
    }
    std::free(node);
}

TextChunkNode* tc_branch(TextChunkStore& store, TextChunkNode* left, TextChunkNode* right) noexcept {
    if (!left) return tc_hold(right);
    if (!right) return tc_hold(left);
    auto* node = store.free_branches;
    if (node) {
        store.free_branches = node->left;
        --store.free_branch_count;
    } else {
        node = static_cast<TextChunkNode*>(std::malloc(sizeof(TextChunkNode)));
        if (!node) return nullptr;
    }
    *node = {tc_hold(left), tc_hold(right), 1u, left->bytes + right->bytes,
             left->breaks + right->breaks, 1u + std::max(left->height, right->height)};
    return node;
}

TextChunkNode* tc_allocate_leaf(uint32_t bytes, uint32_t breaks) noexcept {
    static_assert(kTextChunkBytes <= UINT16_MAX);
    auto* node = static_cast<TextChunkNode*>(std::malloc(sizeof(TextChunkNode) + breaks * sizeof(uint16_t) + bytes));
    if (!node) return nullptr;
    *node = {nullptr, nullptr, 1u, bytes, breaks, 1u};
    return node;
}

uint32_t tc_count_breaks(Str span) noexcept {
    uint32_t breaks = 0u;
    for (uint32_t i = 0; i < span.length; ++i) breaks += span.chars[i] == '\n';
    return breaks;
}

TextChunkNode* tc_leaf(Str first, Str second = {}) noexcept {
    auto* node = tc_allocate_leaf(first.length + second.length, tc_count_breaks(first) + tc_count_breaks(second));
    if (!node) return nullptr;
    auto* offsets = reinterpret_cast<uint16_t*>(node + 1);
    auto* dest = reinterpret_cast<char*>(offsets + node->breaks);
    uint32_t position = 0u;
    const Str spans[] = {first, second};
    for (const Str span : spans) {
        if (!span.length) continue;
        std::memcpy(dest + position, span.chars, span.length);
        for (uint32_t i = 0u; i < span.length; ++i) {
            if (span.chars[i] == '\n') *offsets++ = static_cast<uint16_t>(position + i + 1u);
        }
        position += span.length;
    }
    return node;
}

TextChunkNode* tc_edit_leaf(const TextChunkNode* leaf, uint32_t first, uint32_t end, Str insert) noexcept {
    const auto* old_offsets = tc_offsets(leaf);
    const auto* kept_prefix = std::upper_bound(old_offsets, old_offsets + leaf->breaks, first);
    const auto* kept_suffix = std::upper_bound(kept_prefix, old_offsets + leaf->breaks, end);
    const uint32_t erased = end - first;
    const uint32_t breaks = leaf->breaks - static_cast<uint32_t>(kept_suffix - kept_prefix) + tc_count_breaks(insert);
    auto* node = tc_allocate_leaf(leaf->bytes - erased + insert.length, breaks);
    if (!node) return nullptr;

    auto* offsets = reinterpret_cast<uint16_t*>(node + 1);
    auto* bytes = reinterpret_cast<char*>(offsets + breaks);
    const char* old_bytes = tc_chars(leaf);
    const size_t prefix_count = static_cast<size_t>(kept_prefix - old_offsets);
    std::memcpy(offsets, old_offsets, prefix_count * sizeof(uint16_t));
    offsets += prefix_count;
    for (uint32_t i = 0u; i < insert.length; ++i) {
        if (insert.chars[i] == '\n') *offsets++ = static_cast<uint16_t>(first + i + 1u);
    }
    if (erased == insert.length) {
        std::memcpy(offsets, kept_suffix,
                    static_cast<size_t>(old_offsets + leaf->breaks - kept_suffix) * sizeof(uint16_t));
    } else {
        for (const auto* offset = kept_suffix; offset != old_offsets + leaf->breaks; ++offset) {
            *offsets++ = static_cast<uint16_t>(*offset - erased + insert.length);
        }
    }
    std::memcpy(bytes, old_bytes, first);
    if (insert.length) std::memcpy(bytes + first, insert.chars, insert.length);
    std::memcpy(bytes + first + insert.length, old_bytes + end, leaf->bytes - end);
    return node;
}

TextChunkNode* tc_balance(TextChunkStore& store, TextChunkNode* left, TextChunkNode* right) noexcept {
    const uint32_t lh = tc_height(left), rh = tc_height(right);
    if (lh <= rh + 1u && rh <= lh + 1u) return tc_branch(store, left, right);
    const bool left_heavy = lh > rh;
    auto* heavy = left_heavy ? left : right;
    auto* outside = left_heavy ? heavy->left : heavy->right;
    auto* inside = left_heavy ? heavy->right : heavy->left;
    auto* light = left_heavy ? right : left;
    if (tc_height(outside) >= tc_height(inside)) {
        auto* rotated = left_heavy ? tc_branch(store, inside, light) : tc_branch(store, light, inside);
        if (!rotated) return nullptr;
        auto* result = left_heavy ? tc_branch(store, outside, rotated) : tc_branch(store, rotated, outside);
        tc_drop(store, rotated);
        return result;
    }
    auto* low = tc_branch(store, left_heavy ? outside : light, inside->left);
    if (!low) return nullptr;
    auto* high = tc_branch(store, inside->right, left_heavy ? light : outside);
    auto* result = high ? tc_branch(store, low, high) : nullptr;
    tc_drop(store, high);
    tc_drop(store, low);
    return result;
}

// All input nodes are borrowed. A returned root owns a separate reference.
TextChunkNode* tc_join(TextChunkStore& store, TextChunkNode* left, TextChunkNode* right) noexcept {
    if (!left || !right) return tc_branch(store, left, right);
    if (left->height > right->height + 1u) {
        auto* tail = tc_join(store, left->right, right);
        if (!tail) return nullptr;
        auto* result = tc_balance(store, left->left, tail);
        tc_drop(store, tail);
        return result;
    }
    if (right->height > left->height + 1u) {
        auto* head = tc_join(store, left, right->left);
        if (!head) return nullptr;
        auto* result = tc_balance(store, head, right->right);
        tc_drop(store, head);
        return result;
    }
    return tc_branch(store, left, right);
}

bool tc_split(TextChunkStore& store, TextChunkNode* node, uint32_t byte,
              TextChunkNode*& left, TextChunkNode*& right) noexcept {
    left = right = nullptr;
    if (byte == 0u) {
        right = tc_hold(node);
        return true;
    }
    if (byte == node->bytes) {
        left = tc_hold(node);
        return true;
    }
    if (node->height == 1u) {
        const char* text = tc_chars(node);
        auto* head = tc_leaf({text, byte});
        if (!head) return false;
        auto* tail = tc_leaf({text + byte, node->bytes - byte});
        if (!tail) {
            tc_drop(store, head);
            return false;
        }
        left = head;
        right = tail;
        return true;
    }
    const uint32_t before = node->left->bytes;
    if (byte == before) {
        left = tc_hold(node->left);
        right = tc_hold(node->right);
        return true;
    }
    TextChunkNode* head;
    TextChunkNode* tail;
    if (byte < before) {
        if (!tc_split(store, node->left, byte, head, tail)) return false;
        right = tc_join(store, tail, node->right);
        tc_drop(store, tail);
        if (!right) {
            tc_drop(store, head);
            return false;
        }
        left = head;
    } else {
        if (!tc_split(store, node->right, byte - before, head, tail)) return false;
        left = tc_join(store, node->left, head);
        tc_drop(store, head);
        if (!left) {
            tc_drop(store, tail);
            return false;
        }
        right = tail;
    }
    return true;
}

TextChunkNode* tc_build(TextChunkStore& store, Str text) noexcept {
    if (text.length <= kTextChunkBytes) return tc_leaf(text);
    // Spare room in initial leaves lets adjacent inserts stay within a leaf.
    constexpr uint32_t target = kTextChunkBytes - kTextChunkBytes / 8u;
    const uint32_t pieces = (text.length - 1u) / target + 1u;
    const uint32_t middle = (pieces / 2u) * target;
    const uint32_t minimum = middle - target / 8u;
    uint32_t split = middle;
    while (split > minimum && text.chars[split - 1u] != '\n') --split;
    if (split == minimum) {
        split = middle;
        uint32_t boundary = split;
        while (boundary > split - 3u && (static_cast<uint8_t>(text.chars[boundary]) & 0xC0u) == 0x80u) --boundary;
        // A malformed run of continuation bytes is still copied literally.
        if ((static_cast<uint8_t>(text.chars[boundary]) & 0xC0u) != 0x80u) split = boundary;
    }
    auto* left = tc_build(store, {text.chars, split});
    if (!left) return nullptr;
    auto* right = tc_build(store, {text.chars + split, text.length - split});
    auto* root = right ? tc_join(store, left, right) : nullptr;
    tc_drop(store, right);
    tc_drop(store, left);
    return root;
}

TextChunkNode* tc_concat(TextChunkStore& store, TextChunkNode* left, TextChunkNode* right) noexcept {
    if (!left || !right) return tc_join(store, left, right);
    const auto* low = left;
    const auto* high = right;
    while (low->right) low = low->right;
    while (high->left) high = high->left;
    if (low->bytes + high->bytes > kTextChunkBytes) return tc_join(store, left, right);
    auto* middle = tc_leaf({tc_chars(low), low->bytes}, {tc_chars(high), high->bytes});
    if (!middle) return nullptr;
    TextChunkNode* before;
    TextChunkNode* last;
    if (!tc_split(store, left, left->bytes - low->bytes, before, last)) {
        tc_drop(store, middle);
        return nullptr;
    }
    tc_drop(store, last);
    TextChunkNode* first;
    TextChunkNode* after;
    if (!tc_split(store, right, high->bytes, first, after)) {
        tc_drop(store, before);
        tc_drop(store, middle);
        return nullptr;
    }
    tc_drop(store, first);
    auto* prefix = tc_join(store, before, middle);
    auto* result = prefix ? tc_join(store, prefix, after) : nullptr;
    tc_drop(store, prefix);
    tc_drop(store, after);
    tc_drop(store, before);
    tc_drop(store, middle);
    return result;
}

const TextChunkNode* tc_at(const TextChunkNode* node, uint32_t& byte) noexcept {
    while (node->height > 1u) {
        if (byte < node->left->bytes) {
            node = node->left;
        } else {
            byte -= node->left->bytes;
            node = node->right;
        }
    }
    return node;
}

TextChunkNode* tc_replace_leaf(TextChunkStore& store, TextChunkNode* node, uint32_t byte,
                              TextChunkNode* leaf) noexcept {
    if (node->height == 1u) return tc_hold(leaf);
    const bool inside_left = byte < node->left->bytes;
    auto* changed = inside_left
        ? tc_replace_leaf(store, node->left, byte, leaf)
        : tc_replace_leaf(store, node->right, byte - node->left->bytes, leaf);
    if (!changed) return nullptr;
    auto* root = inside_left ? tc_branch(store, changed, node->right) : tc_branch(store, node->left, changed);
    tc_drop(store, changed);
    return root;
}

void tc_copy(const TextChunkNode* node, uint32_t first, uint32_t end, char* out) noexcept {
    if (node->height == 1u) {
        std::memcpy(out, tc_chars(node) + first, end - first);
        return;
    }
    const uint32_t before = node->left->bytes;
    if (first < before) tc_copy(node->left, first, std::min(before, end), out);
    if (end > before) {
        const uint32_t split = std::max(first, before);
        tc_copy(node->right, split - before, end - before, out + (split - first));
    }
}

void tc_clear_borrows(TextChunkStore& store) noexcept {
    while (store.borrowed) {
        auto* current = store.borrowed;
        store.borrowed = current->next;
        std::free(current);
    }
    std::free(store.borrow_slots);
    store.borrow_slots = nullptr;
    store.borrow_cap = 0u;
    store.borrow_count = 0u;
}

inline uint64_t tc_borrow_hash(uint32_t first, uint32_t length) noexcept {
    return hash_u64((uint64_t(first) << 32u) | uint64_t(length));
}

void tc_borrow_index_insert(const TextChunkStore* store, TextChunkBorrow* item) noexcept {
    if (!store->borrow_slots || (store->borrow_count + 1u) * 2u > store->borrow_cap) {
        uint32_t next_cap = store->borrow_cap ? (store->borrow_cap * 2u) : 64u;
        while (next_cap < store->borrow_count * 2u + 2u) {
            if (next_cap > (UINT32_MAX >> 1u)) return;
            next_cap <<= 1u;
        }
        auto** next = static_cast<TextChunkBorrow**>(std::calloc(next_cap, sizeof(TextChunkBorrow*)));
        if (!next) {
            std::free(store->borrow_slots);
            store->borrow_slots = nullptr;
            store->borrow_cap = 0u;
            return;
        }
        const uint32_t mask = next_cap - 1u;
        for (auto* b = store->borrowed; b; b = b->next) {
            uint32_t slot = static_cast<uint32_t>(tc_borrow_hash(b->first, b->length)) & mask;
            while (next[slot]) slot = (slot + 1u) & mask;
            next[slot] = b;
        }
        std::free(store->borrow_slots);
        store->borrow_slots = next;
        store->borrow_cap = next_cap;
        return;
    }
    const uint32_t mask = store->borrow_cap - 1u;
    uint32_t slot = static_cast<uint32_t>(tc_borrow_hash(item->first, item->length)) & mask;
    while (store->borrow_slots[slot]) slot = (slot + 1u) & mask;
    store->borrow_slots[slot] = item;
}

void tc_collect_line_starts(const TextChunkNode* node, uint32_t byte, uint32_t* out) noexcept {
    if (node->height > 1u) {
        const auto* left = node->left;
        if (left->breaks) tc_collect_line_starts(left, byte, out);
        if (node->right->breaks) tc_collect_line_starts(node->right, byte + left->bytes, out + left->breaks);
        return;
    }
    const uint16_t* offsets = tc_offsets(node);
    for (uint32_t i = 0; i < node->breaks; ++i) out[i] = byte + offsets[i];
}

uint32_t tc_line_index_limit(const TextChunkNode* root) noexcept {
    return std::min(kTextChunkLineIndexMaxLines, tc_bytes(root) / kTextChunkLineIndexTextBytesPerEntry);
}

bool tc_build_line_index(TextChunkLineIndex& index, const TextChunkNode* root) noexcept {
    const uint32_t count = root->breaks;
    if (count > index.capacity) {
        const uint32_t reserve = std::min(tc_line_index_limit(root),
            std::max(count, index.capacity + index.capacity / 2u));
        auto* starts = static_cast<uint32_t*>(std::realloc(index.starts, size_t(reserve) * sizeof(uint32_t)));
        if (!starts) {
            index.reads.store(kLineIndexDisabled, std::memory_order_release);
            return false;
        }
        index.starts = starts;
        index.capacity = reserve;
    }
    tc_collect_line_starts(root, 0u, index.starts);
    index.idle_edits = 0u;
    index.reads.store(kLineIndexReady, std::memory_order_release);
    return true;
}

void tc_reset_line_index(TextChunkLineIndex& index, const TextChunkNode* root) noexcept {
    const uint32_t lines = tc_breaks(root);
    const uint32_t limit = tc_line_index_limit(root);
    const bool eligible = lines >= kTextChunkLineIndexMinLines && lines <= limit;
    if (index.starts && (!eligible || index.capacity > limit || lines <= index.capacity / 2u ||
        ++index.idle_edits == kTextChunkLineIndexIdleEdits)) {
        std::free(index.starts);
        index.starts = nullptr;
        index.capacity = 0u;
        index.idle_edits = 0u;
    }
    index.reads.store(eligible ? 0u : kLineIndexDisabled, std::memory_order_relaxed);
}
} // namespace

TextChunkStore* text_chunks_create() noexcept {
    void* memory = std::malloc(sizeof(TextChunkStore));
    if (!memory) return nullptr;
    auto* store = new (memory) TextChunkStore{};
    store->identity = next_chunk_identity.fetch_add(1u, std::memory_order_relaxed);
    store->line_index.reads.store(kLineIndexDisabled, std::memory_order_relaxed);
    return store;
}

void text_chunks_destroy(TextChunkStore* store) noexcept {
    tc_drop(*store, store->root);
    tc_clear_borrows(*store);
    while (store->free_branches) {
        auto* branch = store->free_branches;
        store->free_branches = branch->left;
        std::free(branch);
    }
    std::free(store->line_index.starts);
    std::free(store);
}

TextChunkNode* text_chunks_acquire(TextChunkStore* store) noexcept { return tc_hold(store->root); }

void text_chunks_release(TextChunkStore* store, TextChunkNode* node) noexcept { tc_drop(*store, node); }

bool text_chunks_replace(TextChunkStore* store, TextChunkNode*& owned,
                         uint32_t first, uint32_t end, Str normalized) noexcept {
    if (first == end && !normalized.length) return true;
    const uint32_t erased = end - first;
    if (owned && normalized.length <= kTextChunkBytes) {
        const uint32_t byte = std::min(first, owned->bytes - 1u);
        uint32_t local = byte;
        const auto* leaf = tc_at(owned, local);
        local += first - byte;
        const uint32_t retained = leaf->bytes - local;
        if (erased <= retained) {
            const uint32_t bytes = leaf->bytes - erased + normalized.length;
            if (bytes && bytes <= kTextChunkBytes &&
                (erased <= normalized.length || bytes >= kTextChunkBytes / 2u || leaf == owned)) {
                auto* changed = tc_edit_leaf(leaf, local, local + erased, normalized);
                if (!changed) return false;
                auto* root = tc_replace_leaf(*store, owned, byte, changed);
                tc_drop(*store, changed);
                if (!root) return false;
                tc_drop(*store, owned);
                owned = root;
                return true;
            }
        }
    }

    auto* inserted = normalized.length ? tc_build(*store, normalized) : nullptr;
    if (normalized.length && !inserted) return false;
    TextChunkNode* left;
    TextChunkNode* tail;
    if (!tc_split(*store, owned, first, left, tail)) {
        tc_drop(*store, inserted);
        return false;
    }
    TextChunkNode* removed;
    TextChunkNode* right;
    const bool split = tc_split(*store, tail, erased, removed, right);
    tc_drop(*store, tail);
    tc_drop(*store, removed);
    auto* prefix = split ? tc_concat(*store, left, inserted) : nullptr;
    const bool ready = split && (prefix || (!left && !inserted));
    auto* root = ready ? tc_concat(*store, prefix, right) : nullptr;
    const bool success = ready && (root || (!prefix && !right));
    tc_drop(*store, prefix);
    tc_drop(*store, right);
    tc_drop(*store, left);
    tc_drop(*store, inserted);
    if (!success) return false;
    tc_drop(*store, owned);
    owned = root;
    return true;
}

void text_chunks_commit(TextChunkStore* store, TextChunkNode* owned) noexcept {
    tc_clear_borrows(*store);
    if (store->root != owned) {
        ++store->revision;
        tc_reset_line_index(store->line_index, owned);
    }
    tc_drop(*store, store->root);
    store->root = owned;
}

uint32_t text_chunks_size(const TextChunkStore* store) noexcept { return tc_bytes(store->root); }

uint32_t text_chunks_breaks(const TextChunkStore* store) noexcept { return tc_breaks(store->root); }

uint32_t text_chunks_line_start(const TextChunkStore* store, uint32_t line) noexcept {
    if (!line) return 0u;
    auto& index = store->line_index;
    uint32_t reads = index.reads.load(std::memory_order_acquire);
    if (reads == kLineIndexReady) return index.starts[line - 1u];
    const auto* node = store->root;
    auto& cursor = chunk_line_cursor;
    if (cursor.identity == store->identity && cursor.revision == store->revision) {
        const uint32_t previous = cursor.previous;
        cursor.previous = line;
        if (line > cursor.first_line && line - cursor.first_line <= cursor.leaf->breaks) {
            return cursor.byte + tc_offsets(cursor.leaf)[line - cursor.first_line - 1u];
        }
        const uint32_t distance = line > previous ? line - previous : previous - line;
        if (reads < kTextChunkLineIndexReads && distance > kTextChunkLineIndexMinJump) {
            const uint32_t next = reads + 1u;
            if (index.reads.compare_exchange_weak(reads, next, std::memory_order_relaxed) &&
                next == kTextChunkLineIndexReads && tc_build_line_index(index, node)) {
                return index.starts[line - 1u];
            }
        }
    }
    uint32_t byte = 0u;
    const uint32_t requested = line;
    while (node->height > 1u) {
        const auto* left = node->left;
        if (line <= left->breaks) {
            node = left;
        } else {
            line -= left->breaks;
            byte += left->bytes;
            node = node->right;
        }
    }
    cursor = {store->identity, store->revision, node, requested - line, byte, requested};
    return byte + tc_offsets(node)[line - 1u];
}

uint32_t text_chunks_line_at(const TextChunkStore* store, uint32_t byte) noexcept {
    const auto* node = store->root;
    if (byte == tc_bytes(node)) return tc_breaks(node);
    uint32_t line = 0u;
    while (node->height > 1u) {
        const auto* left = node->left;
        if (byte < left->bytes) {
            node = left;
        } else {
            byte -= left->bytes;
            line += left->breaks;
            node = node->right;
        }
    }
    const auto* offsets = tc_offsets(node);
    return line + static_cast<uint32_t>(std::upper_bound(offsets, offsets + node->breaks, byte) - offsets);
}

Str text_chunks_span(const TextChunkStore* store, uint32_t byte) noexcept {
    if (byte >= tc_bytes(store->root)) return str_lit("");
    const auto* leaf = tc_at(store->root, byte);
    return {tc_chars(leaf) + byte, leaf->bytes - byte};
}

void text_chunks_copy(const TextChunkStore* store, uint32_t first, uint32_t end, char* out) noexcept {
    if (first != end) tc_copy(store->root, first, end, out);
}

Str text_chunks_borrow(const TextChunkStore* store, uint32_t first, uint32_t end) noexcept {
    const uint32_t length = end - first;
    const Str direct = text_chunks_span(store, first);
    if (length <= direct.length) return {direct.chars, length};
    if (store->borrow_slots && store->borrow_cap > 0u) {
        const uint32_t mask = store->borrow_cap - 1u;
        uint32_t slot = static_cast<uint32_t>(tc_borrow_hash(first, length)) & mask;
        for (;;) {
            const auto* item = store->borrow_slots[slot];
            if (!item) break;
            if (item->first == first && item->length == length) {
                return {reinterpret_cast<const char*>(item + 1), length};
            }
            slot = (slot + 1u) & mask;
        }
    } else {
        for (const auto* item = store->borrowed; item; item = item->next) {
            if (item->first == first && item->length == length) return {reinterpret_cast<const char*>(item + 1), length};
        }
    }
#if SIZE_MAX <= UINT32_MAX
    if (length > SIZE_MAX - sizeof(TextChunkBorrow) - 1u) return {};
#endif
    auto* item = static_cast<TextChunkBorrow*>(std::malloc(sizeof(TextChunkBorrow) + size_t(length) + 1u));
    if (!item) return {};
    auto* text = reinterpret_cast<char*>(item + 1);
    tc_copy(store->root, first, end, text);
    text[length] = '\0';
    *item = {store->borrowed, first, length};
    store->borrowed = item;
    ++store->borrow_count;
    if (store->borrow_count >= 8u || store->borrow_slots) {
        tc_borrow_index_insert(store, item);
    }
    return {text, length};
}
} // namespace etch
