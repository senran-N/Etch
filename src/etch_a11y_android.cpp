#include "etch_internal.h"

#if !defined(ETCH_USE_ACCESSKIT) && defined(__ANDROID__) && ETCH_ENABLE_OS_A11Y

#include <jni.h>

namespace etch {
namespace {

struct AndroidA11yWindow {
    Context* ctx;
    ClaimedWindowSlot* slot;
    uint64_t generation;
};

struct AndroidNodeInfo {
    int32_t anchor = -1, cursor = -1;
    int32_t rows = -1, cols = -1, row = -1, col = -1;
};

struct AndroidA11ySnapshot {
    SDL_AtomicInt refs;
    uint32_t count;
    uint32_t slot_count;
    uint64_t generation;
    uint64_t signature;
    char increase_label[64];
    char decrease_label[64];
    uint32_t* slots() noexcept { return reinterpret_cast<uint32_t*>(info() + count); }
    A11ySnapshotView view() noexcept { return {{nodes(), count}, {slots(), slot_count}}; }
    AndroidNodeInfo* info() noexcept { return reinterpret_cast<AndroidNodeInfo*>(nodes() + count); }
    A11yNode* nodes() noexcept { return reinterpret_cast<A11yNode*>(this + 1); }
};

static_assert(alignof(AndroidA11ySnapshot) >= alignof(A11yNode));

// The published snapshot owns one reference. JNI readers retain it while using its text and nodes.
SDL_SpinLock android_a11y_lock = 0;
SDL_AtomicInt android_service_active{};
AndroidA11ySnapshot* android_a11y_snapshot = nullptr;
jclass android_a11y_bridge = nullptr;
// Only the SDL thread uses these two values.
AndroidA11yWindow* android_a11y_window = nullptr;
uint64_t android_a11y_generation = 0u;

AndroidA11ySnapshot* android_a11y_acquire() noexcept {
    SDL_LockSpinlock(&android_a11y_lock);
    AndroidA11ySnapshot* snapshot = android_a11y_snapshot;
    if (snapshot) SDL_AtomicIncRef(&snapshot->refs);
    SDL_UnlockSpinlock(&android_a11y_lock);
    return snapshot;
}

void android_a11y_release(AndroidA11ySnapshot* snapshot) noexcept {
    if (snapshot && SDL_AtomicDecRef(&snapshot->refs)) std::free(snapshot);
}

void android_a11y_publish(AndroidA11ySnapshot* snapshot) noexcept {
    SDL_LockSpinlock(&android_a11y_lock);
    AndroidA11ySnapshot* previous = android_a11y_snapshot;
    android_a11y_snapshot = snapshot;
    SDL_UnlockSpinlock(&android_a11y_lock);
    android_a11y_release(previous);
}

const A11yNode* android_a11y_find(AndroidA11ySnapshot* snapshot, uint32_t id) noexcept {
    if (!snapshot) return nullptr;
    const uint32_t i = snapshot->view().find_index(id);
    return i == UINT32_MAX ? nullptr : &snapshot->nodes()[i];
}

uint64_t android_a11y_hash(uint64_t hash, const void* data, size_t size) noexcept {
    const auto* bytes = static_cast<const uint8_t*>(data);
    for (size_t i = 0; i < size; ++i) hash = (hash ^ bytes[i]) * 1099511628211ULL;
    return hash;
}

jstring android_a11y_string(JNIEnv* env, Str text) noexcept {
    if (!text.length) return env->NewStringUTF("");
    // JNI NewStringUTF uses modified UTF-8 and cannot represent raw four-byte UTF-8 sequences.
    size_t units = 0;
    for (uint32_t i = 0; i < text.length; ++i) {
        const auto byte = static_cast<uint8_t>(text.chars[i]);
        if ((byte & 0xC0u) != 0x80u) units += byte >= 0xF0u ? 2u : 1u;
    }
    char* utf16 = SDL_iconv_string("UTF-16LE", "UTF-8", text.chars, text.length);
    jstring result = utf16 ? env->NewString(reinterpret_cast<const jchar*>(utf16), static_cast<jsize>(units)) : nullptr;
    SDL_free(utf16);
    return result;
}

void android_a11y_notify_java(bool changed, Str announcement = {}) noexcept {
    auto* env = static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv());
    if (!env) return;
    SDL_LockSpinlock(&android_a11y_lock);
    jclass cls = android_a11y_bridge;
    SDL_UnlockSpinlock(&android_a11y_lock);
    if (!cls) return;
    if (changed) {
        const auto notify = env->GetStaticMethodID(cls, "onAccessibilityTreeChanged", "()V");
        if (notify) env->CallStaticVoidMethod(cls, notify);
        if (env->ExceptionCheck()) env->ExceptionClear();
    }
    if (announcement.length) {
        const auto announce = env->GetStaticMethodID(cls, "onAccessibilityAnnouncement", "(Ljava/lang/String;)V");
        if (announce) {
            if (const auto text = android_a11y_string(env, announcement)) {
                env->CallStaticVoidMethod(cls, announce, text);
                env->DeleteLocalRef(text);
            }
        }
        if (env->ExceptionCheck()) env->ExceptionClear();
    }
}

struct AndroidA11yAction {
    uint64_t generation;
    uint32_t id;
    A11yAction action;
    int32_t anchor = -1, cursor = -1;
};

void SDLCALL android_a11y_dispatch(void* userdata) {
    auto* action = static_cast<AndroidA11yAction*>(userdata);
    if (auto* window = android_a11y_window; window && window->generation == action->generation) {
        if (action->anchor >= 0) {
            if (const auto* node = find_a11y_node(action->id, window->ctx, window->slot->window)) {
                PodBuf<char> scratch{};
                constexpr auto unit = A11yTextUnit::Utf16;
                const auto text = native_a11y_text(*window->ctx, window->slot->ui, *node, unit, scratch);
                native_a11y_select(*window->ctx, window->slot->window, window->slot->ui, *node, text, unit,
                    static_cast<uint32_t>(action->anchor), static_cast<uint32_t>(action->cursor));
                scratch.destroy();
            }
        } else {
            perform_a11y_action(action->id, action->action, 0.0f, {}, window->ctx, window->slot->window);
        }
    }
    std::free(action);
}

} // namespace

bool android_a11y_provider_active() noexcept {
    return SDL_GetAtomicInt(&android_service_active) != 0;
}

void android_a11y_attach_window(Context* ctx, ClaimedWindowSlot* slot) noexcept {
    auto* window = static_cast<AndroidA11yWindow*>(std::malloc(sizeof(AndroidA11yWindow)));
    if (window) {
        *window = {ctx, slot, ++android_a11y_generation};
        slot->os_a11y = window;
    }
}

void android_a11y_detach_window(ClaimedWindowSlot* slot) noexcept {
    auto* window = static_cast<AndroidA11yWindow*>(slot->os_a11y);
    if (window && android_a11y_window == window) {
        android_a11y_window = nullptr;
        android_a11y_publish(nullptr);
        android_a11y_notify_java(true);
    }
    slot->os_a11y = nullptr;
    std::free(window);
}

void android_a11y_notify_commit(Context* ctx, ClaimedWindowSlot* slot) noexcept {
    if (!android_a11y_provider_active()) return;
    auto* window = static_cast<AndroidA11yWindow*>(slot->os_a11y);
    const auto nodes = frame_a11y_nodes(ctx, slot->window);
    const uint32_t root = nodes.empty() ? 0u : nodes.front().id;
    const auto children = nodes.empty() ? nodes : nodes.subspan(1);
    const float dpi = slot->ui.dpi_scale;
    uint64_t signature = android_a11y_hash(14695981039346656037ULL, &dpi, sizeof(dpi));
    size_t text_bytes = 0u;
    for (const A11yNode& n : children) {
        const uint32_t fields[] = {n.id, n.parent_id, static_cast<uint32_t>(n.role),
            n.state_flags & ~A11yState_Hovered, n.actions_mask, n.label.length, n.value_text.length};
        signature = android_a11y_hash(signature, fields, sizeof(fields));
        signature = android_a11y_hash(signature, &n.bounds, sizeof(n.bounds));
        signature = android_a11y_hash(signature, n.label.chars, n.label.length);
        signature = android_a11y_hash(signature, n.value_text.chars, n.value_text.length);
        uint32_t length = n.value_text.length;
        if (n.role == A11yRole::CodeEditor || n.role == A11yRole::TextInput) {
            const auto* ws = state_map_find(&slot->ui.states, n.id);
            const auto* edit = ws ? ws->cold : nullptr;
            if (edit && edit->sel_text_epoch == ctx->arena_epoch) {
                const uint32_t selection[] = {edit->edit_sel_anchor, edit->edit_cursor};
                signature = android_a11y_hash(signature, selection, sizeof(selection));
                if (n.role == A11yRole::CodeEditor && edit->edit_text_buffer) {
                    const auto revision = text_buffer_revision(edit->edit_text_buffer);
                    signature = android_a11y_hash(signature, &edit->edit_text_buffer, sizeof(edit->edit_text_buffer));
                    signature = android_a11y_hash(signature, &revision, sizeof(revision));
                    length = text_buffer_byte_length(edit->edit_text_buffer);
                } else if (n.role == A11yRole::TextInput && !(n.state_flags & A11yState_Password)) {
                    length = edit->sel_text_len;
                    signature = android_a11y_hash(signature, edit->sel_text_ptr, length);
                }
            }
        }
        const uint64_t node_bytes = uint64_t(n.label.length) + length;
        if (node_bytes > SIZE_MAX - text_bytes) return;
        text_bytes += static_cast<size_t>(node_bytes);
    }
    const Str inc_label = resolve_ui_string(ctx->ui_strings.increase, str_lit("Increase"));
    const Str dec_label = resolve_ui_string(ctx->ui_strings.decrease, str_lit("Decrease"));
    signature = android_a11y_hash(signature, inc_label.chars, inc_label.length);
    signature = android_a11y_hash(signature, dec_label.chars, dec_label.length);
    const bool changed = android_a11y_window != window || !android_a11y_snapshot ||
        android_a11y_snapshot->signature != signature;
    if (changed) {
        const auto count = static_cast<uint32_t>(children.size());
        const uint32_t slot_count = a11y_id_slot_count(count);
        const uint64_t fixed = sizeof(AndroidA11ySnapshot) +
            uint64_t(count) * (sizeof(A11yNode) + sizeof(AndroidNodeInfo)) + uint64_t(slot_count) * sizeof(uint32_t);
        if (fixed > SIZE_MAX || text_bytes > SIZE_MAX - fixed) return;
        auto* snapshot = static_cast<AndroidA11ySnapshot*>(std::malloc(static_cast<size_t>(fixed) + text_bytes));
        if (!snapshot) return;
        *snapshot = {{1}, count, slot_count, window->generation, signature, {}, {}};
        if (inc_label.length > 0u) {
            const uint32_t n = utf8_clamp_boundary(inc_label.chars, inc_label.length,
                inc_label.length < 63u ? inc_label.length : 63u);
            std::memcpy(snapshot->increase_label, inc_label.chars, n);
            snapshot->increase_label[n] = '\0';
        }
        if (dec_label.length > 0u) {
            const uint32_t n = utf8_clamp_boundary(dec_label.chars, dec_label.length,
                dec_label.length < 63u ? dec_label.length : 63u);
            std::memcpy(snapshot->decrease_label, dec_label.chars, n);
            snapshot->decrease_label[n] = '\0';
        }
        A11yNode* output = snapshot->nodes();
        auto* info = snapshot->info();
        for (uint32_t i = 0; i < snapshot->count; ++i) info[i] = {};
        auto* text = reinterpret_cast<char*>(snapshot->slots() + slot_count);
        PodBuf<char> scratch{};
        for (const A11yNode& node : children) {
            *output = node;
            const auto idx = static_cast<size_t>(&node - children.data());
            if (node.role == A11yRole::CodeEditor || node.role == A11yRole::TextInput) {
                const auto view = native_a11y_text(*ctx, slot->ui, node, A11yTextUnit::Utf16, scratch);
                output->value_text = view.value;
                if (view.edit) {
                    info[idx].anchor = static_cast<int32_t>(view.anchor);
                    info[idx].cursor = static_cast<int32_t>(view.cursor);
                }
            }
            if (a11y_table_role(node.role)) {
                int rows = 0, cols = 0;
                for (auto r = node.first_child_idx; r < nodes.size(); r = nodes[r].next_sibling_idx) {
                    int col = 0;
                    for (auto c = nodes[r].first_child_idx; c < nodes.size(); c = nodes[c].next_sibling_idx) {
                        info[c - 1].row = rows;
                        info[c - 1].col = col++;
                    }
                    if (col > cols) cols = col;
                    ++rows;
                }
                info[idx].rows = rows;
                info[idx].cols = cols;
            }
            output->parent_id = node.parent_id == root ? 0u : node.parent_id;
            output->bounds = {node.bounds.x * dpi, node.bounds.y * dpi, node.bounds.w * dpi, node.bounds.h * dpi};
            for (Str* value : {&output->label, &output->value_text}) {
                if (!value->length) {
                    *value = {};
                    continue;
                }
                std::memcpy(text, value->chars, value->length);
                value->chars = text;
                text += value->length;
            }
            ++output;
        }
        scratch.destroy();
        a11y_build_id_slots({snapshot->nodes(), count}, {snapshot->slots(), slot_count});
        android_a11y_window = window;
        android_a11y_publish(snapshot);
    }
    WindowUiState& ui = slot->ui;
    const Str announcement = ui.a11y_announce_dirty ? Str{ui.a11y_announce_buf, ui.a11y_announce_len} : Str{};
    ui.a11y_announce_dirty = false;
    android_a11y_notify_java(changed, announcement);
}

} // namespace etch

extern "C" {

JNIEXPORT void JNICALL Java_org_etch_EtchBridge_nativeA11yBind(JNIEnv* env, jclass cls) {
    auto global = static_cast<jclass>(env->NewGlobalRef(cls));
    if (!global) return;
    SDL_LockSpinlock(&etch::android_a11y_lock);
    const bool first = etch::android_a11y_bridge == nullptr;
    if (first) etch::android_a11y_bridge = global;
    SDL_UnlockSpinlock(&etch::android_a11y_lock);
    if (!first) env->DeleteGlobalRef(global);
}

JNIEXPORT void JNICALL Java_org_etch_EtchBridge_nativeA11yServiceActive(JNIEnv*, jclass, jboolean active) {
    SDL_SetAtomicInt(&etch::android_service_active, active == JNI_TRUE);
    SDL_RunOnMainThread([](void*) {
        if (auto* ctx = etch::current_context()) {
            etch::request_redraw(ctx);
            etch::wake_up(ctx);
        }
    }, nullptr, false);
}

JNIEXPORT jint JNICALL Java_org_etch_EtchBridge_nativeA11yNodeCount(JNIEnv*, jclass) {
    auto* snapshot = etch::android_a11y_acquire();
    const jint count = snapshot ? static_cast<jint>(snapshot->count) : 0;
    etch::android_a11y_release(snapshot);
    return count;
}

JNIEXPORT jint JNICALL Java_org_etch_EtchBridge_nativeA11yHitTest(JNIEnv*, jclass, jfloat x, jfloat y) {
    auto* snapshot = etch::android_a11y_acquire();
    jint hit = 0;
    if (snapshot) {
        for (uint32_t i = snapshot->count; i > 0u; --i) {
            const etch::A11yNode& node = snapshot->nodes()[i - 1u];
            if (node.bounds.w > 0.0f && node.bounds.h > 0.0f && node.bounds.contains({x, y}) &&
                (node.actions_mask || node.label.length || node.value_text.length)) {
                hit = static_cast<jint>(node.id);
                break;
            }
        }
    }
    etch::android_a11y_release(snapshot);
    return hit;
}

JNIEXPORT jintArray JNICALL Java_org_etch_EtchBridge_nativeA11yNodeIds(JNIEnv* env, jclass, jint parent_id) {
    auto* snapshot = etch::android_a11y_acquire();
    etch::PodBuf<jint> ids{};
    if (snapshot) {
        for (uint32_t i = 0; i < snapshot->count; ++i) {
            const etch::A11yNode& node = snapshot->nodes()[i];
            if (node.parent_id == static_cast<uint32_t>(parent_id) && !ids.push(static_cast<jint>(node.id))) {
                ids.clear();
                break;
            }
        }
    }
    etch::android_a11y_release(snapshot);
    const auto count = static_cast<jsize>(ids.count);
    const auto result = env->NewIntArray(count);
    if (result && count) env->SetIntArrayRegion(result, 0, count, ids.data);
    ids.destroy();
    return result;
}

JNIEXPORT jintArray JNICALL Java_org_etch_EtchBridge_nativeA11yNodeMeta(JNIEnv* env, jclass, jint node_id) {
    auto* snapshot = etch::android_a11y_acquire();
    const auto* n = etch::android_a11y_find(snapshot, static_cast<uint32_t>(node_id));
    jintArray result = nullptr;
    if (n) {
        const auto r = n->bounds;
        constexpr jsize count = 14;
        const auto& extra = snapshot->info()[n - snapshot->nodes()];
        const jint meta[count] = {static_cast<jint>(n->role), static_cast<jint>(n->state_flags),
            static_cast<jint>(n->actions_mask), static_cast<jint>(std::floor(r.x)), static_cast<jint>(std::floor(r.y)),
            static_cast<jint>(std::ceil(r.x + r.w)), static_cast<jint>(std::ceil(r.y + r.h)), static_cast<jint>(n->parent_id),
            extra.anchor, extra.cursor, extra.rows, extra.cols, extra.row, extra.col};
        result = env->NewIntArray(count);
        if (result) env->SetIntArrayRegion(result, 0, count, meta);
    }
    etch::android_a11y_release(snapshot);
    return result;
}

JNIEXPORT jstring JNICALL Java_org_etch_EtchBridge_nativeA11yNodeText(JNIEnv* env, jclass, jint node_id, jboolean value) {
    auto* snapshot = etch::android_a11y_acquire();
    const auto* node = etch::android_a11y_find(snapshot, static_cast<uint32_t>(node_id));
    const auto result = node ? etch::android_a11y_string(env, value ? node->value_text : node->label) : nullptr;
    etch::android_a11y_release(snapshot);
    return result;
}

JNIEXPORT jstring JNICALL Java_org_etch_EtchBridge_nativeA11yActionLabel(JNIEnv* env, jclass, jboolean increase) {
    auto* snapshot = etch::android_a11y_acquire();
    jstring result = nullptr;
    if (snapshot) {
        const char* text = increase ? snapshot->increase_label : snapshot->decrease_label;
        const etch::Str label = text[0] != '\0'
            ? etch::Str{text, static_cast<uint32_t>(std::strlen(text)), false}
            : (increase ? etch::str_lit("Increase") : etch::str_lit("Decrease"));
        result = etch::android_a11y_string(env, label);
    }
    etch::android_a11y_release(snapshot);
    return result;
}

JNIEXPORT jboolean JNICALL Java_org_etch_EtchBridge_nativeA11yPerformAction(JNIEnv*, jclass, jint node_id, jint value) {
    if (value < 0 || value > static_cast<jint>(etch::A11yAction::ScrollDown)) return JNI_FALSE;
    const auto action = static_cast<etch::A11yAction>(value);
    auto* snapshot = etch::android_a11y_acquire();
    const auto* node = etch::android_a11y_find(snapshot, static_cast<uint32_t>(node_id));
    const bool supported = node && !(node->state_flags & etch::A11yState_Disabled) &&
        (node->actions_mask & etch::a11y_action_bit(action));
    auto* request = supported ? static_cast<etch::AndroidA11yAction*>(std::malloc(sizeof(etch::AndroidA11yAction))) : nullptr;
    if (request) *request = {snapshot->generation, static_cast<uint32_t>(node_id), action};
    etch::android_a11y_release(snapshot);
    if (!request) return JNI_FALSE;
    if (SDL_RunOnMainThread(etch::android_a11y_dispatch, request, false)) return JNI_TRUE;
    std::free(request);
    return JNI_FALSE;
}

JNIEXPORT jboolean JNICALL Java_org_etch_EtchBridge_nativeA11ySetSelection(JNIEnv*, jclass, jint node_id, jint anchor, jint cursor) {
    auto* snapshot = etch::android_a11y_acquire();
    const auto* node = etch::android_a11y_find(snapshot, static_cast<uint32_t>(node_id));
    etch::AndroidA11yAction* request = nullptr;
    uint32_t byte;
    if (node && !(node->state_flags & etch::A11yState_Disabled) && snapshot->info()[node - snapshot->nodes()].cursor >= 0 &&
        anchor >= 0 && cursor >= 0 &&
        etch::a11y_text_byte(node->value_text, static_cast<uint32_t>(anchor), etch::A11yTextUnit::Utf16, byte) &&
        etch::a11y_text_byte(node->value_text, static_cast<uint32_t>(cursor), etch::A11yTextUnit::Utf16, byte)) {
        request = static_cast<etch::AndroidA11yAction*>(std::malloc(sizeof(etch::AndroidA11yAction)));
        if (request) *request = {snapshot->generation, node->id, {}, anchor, cursor};
    }
    etch::android_a11y_release(snapshot);
    if (!request) return JNI_FALSE;
    if (SDL_RunOnMainThread(etch::android_a11y_dispatch, request, false)) return JNI_TRUE;
    std::free(request);
    return JNI_FALSE;
}

} // extern "C"
#endif
