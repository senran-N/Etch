// Semantic UI automation queries and deterministic clock scaling.

#include "etch_internal.h"

namespace etch {

namespace {

char auto_ascii_lower(char c) noexcept {
    return (c >= 'A' && c <= 'Z') ? static_cast<char>(c + ('a' - 'A')) : c;
}

bool auto_contains_ci(Str hay, Str needle) noexcept {
    if (needle.length == 0u) return true;
    if (!hay.chars || !needle.chars || needle.length > hay.length) return false;
    const uint32_t limit = hay.length - needle.length;
    const char n0 = auto_ascii_lower(needle.chars[0]);
    for (uint32_t i = 0u; i <= limit; ++i) {
        if (auto_ascii_lower(hay.chars[i]) != n0) continue;
        bool match = true;
        for (uint32_t j = 1u; j < needle.length; ++j) {
            if (auto_ascii_lower(hay.chars[i + j]) != auto_ascii_lower(needle.chars[j])) {
                match = false;
                break;
            }
        }
        if (match) return true;
    }
    return false;
}

bool auto_node_matches(const A11yNode& node, const AutomationQuery& query) noexcept {
    if (query.role != A11yRole::None && node.role != query.role) return false;
    if (query.label_contains.length > 0u && !auto_contains_ci(node.label, query.label_contains)) return false;
    if ((node.state_flags & query.required_states) != query.required_states) return false;
    if ((node.state_flags & query.forbidden_states) != 0u) return false;
    return true;
}

} // namespace

uint32_t automation_find_nodes(
    const Context* ctx,
    const AutomationQuery& query,
    uint32_t* out_ids,
    uint32_t max_ids,
    SDL_Window* window) noexcept
{
    const Context* c = ctx ? ctx : current_context();
    if (!c) return 0u;
    if (query.label_contains.length > 0u && !query.label_contains.chars) return 0u;
    const std::span<const A11yNode> nodes = frame_a11y_nodes(c, window);
    uint32_t found = 0u;
    for (const A11yNode& node : nodes) {
        if (!auto_node_matches(node, query)) continue;
        if (out_ids) {
            if (found >= max_ids) break;
            out_ids[found++] = node.id;
        } else {
            ++found;
        }
    }
    return found;
}

bool automation_assert_node(
    const Context* ctx,
    const AutomationQuery& query,
    A11yNode* out_node,
    SDL_Window* window) noexcept
{
    const Context* c = ctx ? ctx : current_context();
    if (!c) return false;
    if (query.label_contains.length > 0u && !query.label_contains.chars) return false;
    const std::span<const A11yNode> nodes = frame_a11y_nodes(c, window);
    for (const A11yNode& node : nodes) {
        if (!auto_node_matches(node, query)) continue;
        if (out_node) *out_node = node;
        return true;
    }
    return false;
}

// Note: set_time_scale(Context*, float) is currently defined in src/etch_motion.cpp.
float time_scale(const Context* ctx) noexcept {
    const Context* c = ctx ? ctx : current_context();
    return c ? c->time_scale : 1.0f;
}

} // namespace etch
