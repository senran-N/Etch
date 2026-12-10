#pragma once

#include "etch/etch.h"

namespace etch {

bool verify_grapheme_conformance() noexcept;
bool verify_text_undo_ring() noexcept;
bool verify_caret_deadline() noexcept;
bool verify_shader_surface_schedule(const ShaderSurfaceCreateDesc& code) noexcept;
bool verify_arena_exhausted_glyph_pipeline_and_caches() noexcept;
bool verify_sparse_frame_widget_state() noexcept;

void inject_drop_file(Context* ctx, Str utf8_path, SDL_Window* window = nullptr) noexcept;
void inject_drop_text(Context* ctx, Str utf8_text, SDL_Window* window = nullptr) noexcept;
void inject_os_drop_begin(Context* ctx, Vec2 logical_pos, SDL_Window* window = nullptr) noexcept;
void inject_os_drop_move(Context* ctx, Vec2 logical_pos, SDL_Window* window = nullptr) noexcept;
void inject_os_drop_complete(Context* ctx, Vec2 logical_pos, SDL_Window* window = nullptr) noexcept;
void inject_file_dialog_result(Context* ctx, uint32_t request_tag, std::span<const Str> paths, bool cancelled = false, int32_t selected_filter = -1) noexcept;
void inject_file_dialog_result(FileDialogInbox* inbox, uint32_t tag, std::span<const Str> paths, bool cancelled = false, int32_t filter = -1) noexcept;
// Holds the same native callback cookie as a real request but never opens a dialog.
struct TestDialogCancellation { void* token; void (*deliver)(void*) noexcept; };
TestDialogCancellation prepare_dialog_cancellation(FileDialogInbox* inbox, uint32_t tag) noexcept;
void rebuild_gpu_batches_for_test(Context* ctx) noexcept;
bool verify_opaque_backdrop_depth() noexcept;
bool verify_vlist_splice_and_fenwick_property() noexcept;
bool verify_text_chunks_avl_rope_property() noexcept;
bool verify_statemap_lifecycle_property() noexcept;
bool verify_hinted_reprobe_table_property() noexcept;
bool verify_emoji_reprobe_table_property() noexcept;
bool verify_sprite_update_uv_epoch_property() noexcept;
bool verify_i18n_shaping_and_fallback_internal() noexcept;

} // namespace etch
