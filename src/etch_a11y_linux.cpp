// Linux AT-SPI2 D-Bus accessibility backend.

#include "etch_internal.h"

#ifndef ETCH_ENABLE_OS_A11Y
#    define ETCH_ENABLE_OS_A11Y 1
#endif

#if !defined(ETCH_USE_ACCESSKIT) && defined(__linux__) && !defined(__ANDROID__) && ETCH_ENABLE_OS_A11Y
#    include <dlfcn.h>
namespace etch {
namespace {

struct DBusConnection;
struct DBusMessage;

struct DBusError {
    const char* name;
    const char* message;
    unsigned int dummy1 : 1;
    unsigned int dummy2 : 1;
    unsigned int dummy3 : 1;
    unsigned int dummy4 : 1;
    unsigned int dummy5 : 1;
    void* padding1;
};

struct DBusMessageIter {
    void* dummy1;
    void* dummy2;
    uint32_t dummy3;
    int dummy4;
    int dummy5;
    int dummy6;
    int dummy7;
    int dummy8;
    int dummy9;
    int dummy10;
    int dummy11;
    int pad1;
    void* pad2;
    void* pad3;
};

enum DBusHandlerResult : int {
    DBUS_HANDLER_RESULT_HANDLED = 0,
    DBUS_HANDLER_RESULT_NOT_YET_HANDLED = 1,
    DBUS_HANDLER_RESULT_NEED_MEMORY = 2,
};

using DBusHandleMessageFn = DBusHandlerResult (*)(DBusConnection*, DBusMessage*, void*);

struct LinuxDBusApi {
    void* so;
    bool loaded;
    bool ok;
    void (*error_init)(DBusError*);
    int (*error_is_set)(const DBusError*);
    void (*error_free)(DBusError*);
    DBusConnection* (*bus_get)(int, DBusError*);
    DBusConnection* (*conn_open)(const char*, DBusError*);
    DBusConnection* (*conn_open_private)(const char*, DBusError*);
    void (*conn_close)(DBusConnection*);
    int (*bus_register)(DBusConnection*, DBusError*);
    const char* (*bus_get_unique_name)(DBusConnection*);
    void (*conn_unref)(DBusConnection*);
    int (*conn_send)(DBusConnection*, DBusMessage*, uint32_t*);
    DBusMessage* (*conn_send_block)(DBusConnection*, DBusMessage*, int, DBusError*);
    void (*conn_flush)(DBusConnection*);
    int (*conn_read_write)(DBusConnection*, int);
    int (*conn_dispatch_msg)(DBusConnection*);
    int (*conn_add_filter)(DBusConnection*, DBusHandleMessageFn, void*, void (*)(void*));
    void (*conn_remove_filter)(DBusConnection*, DBusHandleMessageFn, void*);
    DBusMessage* (*msg_new_call)(const char*, const char*, const char*, const char*);
    DBusMessage* (*msg_new_return)(DBusMessage*);
    DBusMessage* (*msg_new_signal)(const char*, const char*, const char*);
    void (*msg_unref)(DBusMessage*);
    int (*msg_iter_init)(DBusMessage*, DBusMessageIter*);
    int (*msg_iter_next)(DBusMessageIter*);
    void (*msg_iter_recurse)(DBusMessageIter*, DBusMessageIter*);
    void (*msg_iter_init_append)(DBusMessage*, DBusMessageIter*);
    int (*msg_iter_append_basic)(DBusMessageIter*, int, const void*);
    int (*msg_iter_open_container)(DBusMessageIter*, int, const char*, DBusMessageIter*);
    int (*msg_iter_close_container)(DBusMessageIter*, DBusMessageIter*);
    int (*msg_iter_get_arg_type)(DBusMessageIter*);
    void (*msg_iter_get_basic)(DBusMessageIter*, void*);
    int (*msg_is_call)(DBusMessage*, const char*, const char*);
    const char* (*msg_get_path)(DBusMessage*);
};

LinuxDBusApi g_linux_dbus = {};

struct LinuxAtSpiSlot {
    Context* ctx;
    ClaimedWindowSlot* claimed;
    SDL_Window* window;
    DBusConnection* a11y_conn;
    char unique_name[128];
    uint64_t prev_struct_hash;
    uint32_t prev_focus_id;
    uint32_t prev_anchor_byte, prev_cursor_byte;
    bool has_prev_snapshot;
    bool is_private;
};

template <typename Fn>
Fn linux_load_sym(void* so, const char* name) noexcept {
    return reinterpret_cast<Fn>(dlsym(so, name));
}

bool ensure_linux_dbus_api() noexcept {
    if (g_linux_dbus.loaded) return g_linux_dbus.ok;
    g_linux_dbus.loaded = true;
    g_linux_dbus.so = dlopen("libdbus-1.so.3", RTLD_LAZY | RTLD_LOCAL);
    if (!g_linux_dbus.so) return false;
    g_linux_dbus.error_init = linux_load_sym<decltype(g_linux_dbus.error_init)>(g_linux_dbus.so, "dbus_error_init");
    g_linux_dbus.error_is_set = linux_load_sym<decltype(g_linux_dbus.error_is_set)>(g_linux_dbus.so, "dbus_error_is_set");
    g_linux_dbus.error_free = linux_load_sym<decltype(g_linux_dbus.error_free)>(g_linux_dbus.so, "dbus_error_free");
    g_linux_dbus.bus_get = linux_load_sym<decltype(g_linux_dbus.bus_get)>(g_linux_dbus.so, "dbus_bus_get");
    g_linux_dbus.conn_open = linux_load_sym<decltype(g_linux_dbus.conn_open)>(g_linux_dbus.so, "dbus_connection_open");
    g_linux_dbus.conn_open_private = linux_load_sym<decltype(g_linux_dbus.conn_open_private)>(g_linux_dbus.so, "dbus_connection_open_private");
    g_linux_dbus.conn_close = linux_load_sym<decltype(g_linux_dbus.conn_close)>(g_linux_dbus.so, "dbus_connection_close");
    g_linux_dbus.bus_register = linux_load_sym<decltype(g_linux_dbus.bus_register)>(g_linux_dbus.so, "dbus_bus_register");
    g_linux_dbus.bus_get_unique_name = linux_load_sym<decltype(g_linux_dbus.bus_get_unique_name)>(g_linux_dbus.so, "dbus_bus_get_unique_name");
    g_linux_dbus.conn_unref = linux_load_sym<decltype(g_linux_dbus.conn_unref)>(g_linux_dbus.so, "dbus_connection_unref");
    g_linux_dbus.conn_send = linux_load_sym<decltype(g_linux_dbus.conn_send)>(g_linux_dbus.so, "dbus_connection_send");
    g_linux_dbus.conn_send_block = linux_load_sym<decltype(g_linux_dbus.conn_send_block)>(g_linux_dbus.so, "dbus_connection_send_with_reply_and_block");
    g_linux_dbus.conn_flush = linux_load_sym<decltype(g_linux_dbus.conn_flush)>(g_linux_dbus.so, "dbus_connection_flush");
    g_linux_dbus.conn_read_write = linux_load_sym<decltype(g_linux_dbus.conn_read_write)>(g_linux_dbus.so, "dbus_connection_read_write");
    g_linux_dbus.conn_dispatch_msg = linux_load_sym<decltype(g_linux_dbus.conn_dispatch_msg)>(g_linux_dbus.so, "dbus_connection_dispatch");
    g_linux_dbus.conn_add_filter = linux_load_sym<decltype(g_linux_dbus.conn_add_filter)>(g_linux_dbus.so, "dbus_connection_add_filter");
    g_linux_dbus.conn_remove_filter = linux_load_sym<decltype(g_linux_dbus.conn_remove_filter)>(g_linux_dbus.so, "dbus_connection_remove_filter");
    g_linux_dbus.msg_new_call = linux_load_sym<decltype(g_linux_dbus.msg_new_call)>(g_linux_dbus.so, "dbus_message_new_method_call");
    g_linux_dbus.msg_new_return = linux_load_sym<decltype(g_linux_dbus.msg_new_return)>(g_linux_dbus.so, "dbus_message_new_method_return");
    g_linux_dbus.msg_new_signal = linux_load_sym<decltype(g_linux_dbus.msg_new_signal)>(g_linux_dbus.so, "dbus_message_new_signal");
    g_linux_dbus.msg_unref = linux_load_sym<decltype(g_linux_dbus.msg_unref)>(g_linux_dbus.so, "dbus_message_unref");
    g_linux_dbus.msg_iter_init = linux_load_sym<decltype(g_linux_dbus.msg_iter_init)>(g_linux_dbus.so, "dbus_message_iter_init");
    g_linux_dbus.msg_iter_next = linux_load_sym<decltype(g_linux_dbus.msg_iter_next)>(g_linux_dbus.so, "dbus_message_iter_next");
    g_linux_dbus.msg_iter_recurse = linux_load_sym<decltype(g_linux_dbus.msg_iter_recurse)>(g_linux_dbus.so, "dbus_message_iter_recurse");
    g_linux_dbus.msg_iter_init_append = linux_load_sym<decltype(g_linux_dbus.msg_iter_init_append)>(g_linux_dbus.so, "dbus_message_iter_init_append");
    g_linux_dbus.msg_iter_append_basic = linux_load_sym<decltype(g_linux_dbus.msg_iter_append_basic)>(g_linux_dbus.so, "dbus_message_iter_append_basic");
    g_linux_dbus.msg_iter_open_container = linux_load_sym<decltype(g_linux_dbus.msg_iter_open_container)>(g_linux_dbus.so, "dbus_message_iter_open_container");
    g_linux_dbus.msg_iter_close_container = linux_load_sym<decltype(g_linux_dbus.msg_iter_close_container)>(g_linux_dbus.so, "dbus_message_iter_close_container");
    g_linux_dbus.msg_iter_get_arg_type = linux_load_sym<decltype(g_linux_dbus.msg_iter_get_arg_type)>(g_linux_dbus.so, "dbus_message_iter_get_arg_type");
    g_linux_dbus.msg_iter_get_basic = linux_load_sym<decltype(g_linux_dbus.msg_iter_get_basic)>(g_linux_dbus.so, "dbus_message_iter_get_basic");
    g_linux_dbus.msg_is_call = linux_load_sym<decltype(g_linux_dbus.msg_is_call)>(g_linux_dbus.so, "dbus_message_is_method_call");
    g_linux_dbus.msg_get_path = linux_load_sym<decltype(g_linux_dbus.msg_get_path)>(g_linux_dbus.so, "dbus_message_get_path");
    g_linux_dbus.ok = (g_linux_dbus.error_init && g_linux_dbus.error_is_set && g_linux_dbus.error_free &&
                       g_linux_dbus.bus_get && g_linux_dbus.conn_open && g_linux_dbus.bus_register &&
                       g_linux_dbus.bus_get_unique_name && g_linux_dbus.conn_unref && g_linux_dbus.conn_send &&
                       g_linux_dbus.conn_send_block && g_linux_dbus.conn_flush &&
                       g_linux_dbus.conn_read_write && g_linux_dbus.conn_dispatch_msg &&
                       g_linux_dbus.conn_add_filter && g_linux_dbus.conn_remove_filter && g_linux_dbus.msg_new_call &&
                       g_linux_dbus.msg_new_return && g_linux_dbus.msg_new_signal && g_linux_dbus.msg_unref &&
                       g_linux_dbus.msg_iter_init && g_linux_dbus.msg_iter_next && g_linux_dbus.msg_iter_recurse &&
                       g_linux_dbus.msg_iter_init_append && g_linux_dbus.msg_iter_append_basic &&
                       g_linux_dbus.msg_iter_open_container && g_linux_dbus.msg_iter_close_container &&
                       g_linux_dbus.msg_iter_get_arg_type && g_linux_dbus.msg_iter_get_basic &&
                       g_linux_dbus.msg_is_call && g_linux_dbus.msg_get_path);
    return g_linux_dbus.ok;
}

uint32_t etch_to_atspi_role(A11yRole role) noexcept {
    // Wire values from atspi/atspi-constants.h (AT-SPI2 is dynamically loaded).
    switch (role) {
        case A11yRole::Window:      return 23u; // ATSPI_ROLE_FRAME
        case A11yRole::Group:       return 39u; // ATSPI_ROLE_PANEL
        case A11yRole::Region:      return 39u; // ATSPI_ROLE_PANEL
        case A11yRole::Toolbar:     return 63u; // ATSPI_ROLE_TOOL_BAR
        case A11yRole::MenuBar:     return 34u; // ATSPI_ROLE_MENU_BAR
        case A11yRole::Menu:        return 33u; // ATSPI_ROLE_MENU
        case A11yRole::MenuItem:    return 35u; // ATSPI_ROLE_MENU_ITEM
        case A11yRole::TabList:     return 38u; // ATSPI_ROLE_PAGE_TAB_LIST
        case A11yRole::Tab:         return 37u; // ATSPI_ROLE_PAGE_TAB
        case A11yRole::Dialog:      return 16u; // ATSPI_ROLE_DIALOG
        case A11yRole::ScrollArea:  return 49u; // ATSPI_ROLE_SCROLL_PANE
        case A11yRole::List:        return 31u; // ATSPI_ROLE_LIST
        case A11yRole::ListItem:    return 32u; // ATSPI_ROLE_LIST_ITEM
        case A11yRole::Table:       return 55u; // ATSPI_ROLE_TABLE
        case A11yRole::Grid:        return 55u; // ATSPI_ROLE_TABLE
        case A11yRole::GridCell:    return 56u; // ATSPI_ROLE_TABLE_CELL
        case A11yRole::Tree:        return 65u; // ATSPI_ROLE_TREE
        case A11yRole::TreeItem:    return 91u; // ATSPI_ROLE_TREE_ITEM
        case A11yRole::StaticText:  return 29u; // ATSPI_ROLE_LABEL
        case A11yRole::Button:      return 43u; // ATSPI_ROLE_BUTTON
        case A11yRole::Radio:       return 44u; // ATSPI_ROLE_RADIO_BUTTON
        case A11yRole::RadioGroup:  return 99u; // ATSPI_ROLE_GROUPING
        case A11yRole::Checkbox:    return 7u; // ATSPI_ROLE_CHECK_BOX
        case A11yRole::Switch:      return 62u; // ATSPI_ROLE_TOGGLE_BUTTON
        case A11yRole::Slider:      return 51u; // ATSPI_ROLE_SLIDER
        case A11yRole::SpinButton:  return 52u; // ATSPI_ROLE_SPIN_BUTTON
        case A11yRole::ProgressBar: return 42u; // ATSPI_ROLE_PROGRESS_BAR
        case A11yRole::ComboBox:    return 11u; // ATSPI_ROLE_COMBO_BOX
        case A11yRole::TextInput:   return 61u; // ATSPI_ROLE_TEXT
        case A11yRole::CodeEditor:  return 61u; // ATSPI_ROLE_TEXT
        case A11yRole::Canvas:      return 6u; // ATSPI_ROLE_CANVAS
        case A11yRole::Tooltip:     return 64u; // ATSPI_ROLE_TOOL_TIP
        case A11yRole::Heading:     return 83u; // ATSPI_ROLE_HEADING
        case A11yRole::Link:        return 88u; // ATSPI_ROLE_LINK
        case A11yRole::Document:    return 82u; // ATSPI_ROLE_DOCUMENT_FRAME
        case A11yRole::Math:        return 113u; // ATSPI_ROLE_MATH
        case A11yRole::Figure:      return 27u; // ATSPI_ROLE_IMAGE
        case A11yRole::Alert:       return 2u; // ATSPI_ROLE_ALERT
        case A11yRole::Status:      return 54u; // ATSPI_ROLE_STATUS_BAR
        default:                    return 0u; // ATSPI_ROLE_INVALID
    }
}

void linux_atspi_format_path(char* out, size_t cap, uint32_t elem_id, uint32_t root_id) noexcept {
    if (elem_id == 0u || elem_id == root_id) {
        std::snprintf(out, cap, "/org/a11y/atspi/accessible/root");
    } else {
        std::snprintf(out, cap, "/org/a11y/atspi/accessible/etch_%08X", elem_id);
    }
}

void linux_atspi_emit_object_signal(
    DBusConnection* conn,
    uint32_t elem_id,
    uint32_t root_id,
    const char* member,
    const char* detail,
    int32_t detail1,
    int32_t detail2) noexcept
{
    if (!conn || !g_linux_dbus.ok) return;
    char path[64];
    linux_atspi_format_path(path, sizeof(path), elem_id, root_id);
    DBusMessage* sig = g_linux_dbus.msg_new_signal(path, "org.a11y.atspi.Event.Object", member);
    if (!sig) return;
    DBusMessageIter it = {};
    DBusMessageIter var = {};
    DBusMessageIter dict = {};
    g_linux_dbus.msg_iter_init_append(sig, &it);
    const char* det = detail ? detail : "";
    g_linux_dbus.msg_iter_append_basic(&it, 's', &det);
    g_linux_dbus.msg_iter_append_basic(&it, 'i', &detail1);
    g_linux_dbus.msg_iter_append_basic(&it, 'i', &detail2);
    if (g_linux_dbus.msg_iter_open_container(&it, 'v', "i", &var)) {
        const int32_t zero = 0;
        g_linux_dbus.msg_iter_append_basic(&var, 'i', &zero);
        g_linux_dbus.msg_iter_close_container(&it, &var);
    }
    if (g_linux_dbus.msg_iter_open_container(&it, 'a', "{sv}", &dict)) {
        g_linux_dbus.msg_iter_close_container(&it, &dict);
    }
    g_linux_dbus.conn_send(conn, sig, nullptr);
    g_linux_dbus.msg_unref(sig);
}

void linux_atspi_emit_announcement(
    DBusConnection* conn,
    uint32_t elem_id,
    uint32_t root_id,
    const char* text,
    int32_t politeness) noexcept
{
    if (!conn || !g_linux_dbus.ok || !text || text[0] == '\0') return;
    char path[64];
    linux_atspi_format_path(path, sizeof(path), elem_id, root_id);
    DBusMessage* sig = g_linux_dbus.msg_new_signal(path, "org.a11y.atspi.Event.Object", "Announcement");
    if (!sig) return;
    DBusMessageIter it = {};
    DBusMessageIter var = {};
    DBusMessageIter dict = {};
    g_linux_dbus.msg_iter_init_append(sig, &it);
    const char* empty = "";
    const int32_t zero = 0;
    g_linux_dbus.msg_iter_append_basic(&it, 's', &empty);
    g_linux_dbus.msg_iter_append_basic(&it, 'i', &politeness);
    g_linux_dbus.msg_iter_append_basic(&it, 'i', &zero);
    if (g_linux_dbus.msg_iter_open_container(&it, 'v', "s", &var)) {
        g_linux_dbus.msg_iter_append_basic(&var, 's', &text);
        g_linux_dbus.msg_iter_close_container(&it, &var);
    }
    if (g_linux_dbus.msg_iter_open_container(&it, 'a', "{sv}", &dict)) {
        g_linux_dbus.msg_iter_close_container(&it, &dict);
    }
    g_linux_dbus.conn_send(conn, sig, nullptr);
    g_linux_dbus.msg_unref(sig);
}

const char* etch_to_atspi_role_name(A11yRole role) noexcept {
    switch (role) {
        case A11yRole::Window:      return "frame";
        case A11yRole::Group:       return "panel";
        case A11yRole::Region:      return "panel";
        case A11yRole::Toolbar:     return "tool bar";
        case A11yRole::MenuBar:     return "menu bar";
        case A11yRole::Menu:        return "menu";
        case A11yRole::MenuItem:    return "menu item";
        case A11yRole::TabList:     return "page tab list";
        case A11yRole::Tab:         return "page tab";
        case A11yRole::Dialog:      return "dialog";
        case A11yRole::ScrollArea:  return "scroll pane";
        case A11yRole::List:        return "list";
        case A11yRole::ListItem:    return "list item";
        case A11yRole::Table:       return "table";
        case A11yRole::Grid:        return "table";
        case A11yRole::GridCell:    return "table cell";
        case A11yRole::Tree:        return "tree";
        case A11yRole::TreeItem:    return "tree item";
        case A11yRole::StaticText:  return "label";
        case A11yRole::Button:      return "push button";
        case A11yRole::Radio:       return "radio button";
        case A11yRole::RadioGroup:  return "grouping";
        case A11yRole::Checkbox:    return "check box";
        case A11yRole::Switch:      return "toggle button";
        case A11yRole::Slider:      return "slider";
        case A11yRole::SpinButton:  return "spin button";
        case A11yRole::ProgressBar: return "progress bar";
        case A11yRole::ComboBox:    return "combo box";
        case A11yRole::TextInput:   return "text";
        case A11yRole::CodeEditor:  return "text";
        case A11yRole::Canvas:      return "canvas";
        case A11yRole::Tooltip:     return "tool tip";
        case A11yRole::Heading:     return "heading";
        case A11yRole::Link:        return "link";
        case A11yRole::Document:    return "document frame";
        case A11yRole::Math:        return "math";
        case A11yRole::Figure:      return "image";
        case A11yRole::Alert:       return "alert";
        case A11yRole::Status:      return "status bar";
        default:                    return "invalid";
    }
}

void linux_atspi_append_ref(DBusMessageIter* it, const char* bus_name, const char* obj_path) noexcept {
    DBusMessageIter st = {};
    if (g_linux_dbus.msg_iter_open_container(it, 'r', nullptr, &st)) {
        const char* bn = bus_name ? bus_name : "";
        const char* op = (obj_path && obj_path[0]) ? obj_path : "/org/a11y/atspi/null";
        g_linux_dbus.msg_iter_append_basic(&st, 's', &bn);
        g_linux_dbus.msg_iter_append_basic(&st, 'o', &op);
        g_linux_dbus.msg_iter_close_container(it, &st);
    }
}

void linux_atspi_fill_cstr(Str s, char* buf, size_t cap) noexcept {
    if (!buf || cap == 0u) return;
    if (!s.chars || s.length == 0u) {
        buf[0] = '\0';
        return;
    }
    const uint32_t raw_n = (s.length < cap - 1u) ? s.length : static_cast<uint32_t>(cap - 1u);
    const uint32_t n = utf8_clamp_boundary(s.chars, s.length, raw_n);
    if (n > 0u) std::memcpy(buf, s.chars, n);
    buf[n] = '\0';
}

void linux_atspi_drain_conn(DBusConnection* conn) noexcept {
    constexpr int kDBusDispatchDataRemains = 0;
    if (!conn || !g_linux_dbus.ok) return;
    (void)g_linux_dbus.conn_read_write(conn, 0);
    for (int iter = 0; iter < 32; ++iter) {
        if (g_linux_dbus.conn_dispatch_msg(conn) != kDBusDispatchDataRemains) break;
    }
    g_linux_dbus.conn_flush(conn);
}

void linux_atspi_node_extents(const Context* ctx, SDL_Window* win, const A11yNode& an, int32_t* x, int32_t* y, int32_t* w, int32_t* h, uint32_t coord_type) noexcept {
    int wx = 0, wy = 0;
    if (win && coord_type == 0u) { // ATSPI_COORD_TYPE_SCREEN = 0
        SDL_GetWindowPosition(win, &wx, &wy);
    }
    const WindowUiState* ui = (ctx && win) ? window_ui(ctx, win) : nullptr;
    float density = win ? SDL_GetWindowPixelDensity(win) : 1.0f;
    if (density <= 0.0f) density = 1.0f;
    const float scale = (ui && ui->dpi_scale > 0.0f) ? (ui->dpi_scale / density) : 1.0f;
    *x = wx + static_cast<int32_t>(std::lround(an.bounds.x * scale));
    *y = wy + static_cast<int32_t>(std::lround(an.bounds.y * scale));
    *w = static_cast<int32_t>(std::lround(an.bounds.w * scale));
    *h = static_cast<int32_t>(std::lround(an.bounds.h * scale));
}

DBusHandlerResult linux_atspi_filter(DBusConnection* conn, DBusMessage* msg, void* userdata) noexcept {
    auto* ats = static_cast<LinuxAtSpiSlot*>(userdata);
    if (!ats || !ats->ctx || !ats->window || !msg) return DBUS_HANDLER_RESULT_NOT_YET_HANDLED;
    const char* path = g_linux_dbus.msg_get_path(msg);
    if (!path) return DBUS_HANDLER_RESULT_NOT_YET_HANDLED;

    uint32_t elem_id = 0u;
    const bool is_root_path = (std::strcmp(path, "/org/a11y/atspi/accessible/root") == 0);
    if (!is_root_path) {
        constexpr const char* kPrefix = "/org/a11y/atspi/accessible/etch_";
        constexpr size_t kPrefixLen = 32u;
        if (std::strncmp(path, kPrefix, kPrefixLen) != 0) return DBUS_HANDLER_RESULT_NOT_YET_HANDLED;
        if (std::sscanf(path + kPrefixLen, "%X", &elem_id) != 1) return DBUS_HANDLER_RESULT_NOT_YET_HANDLED;
    }

    const auto span = frame_a11y_nodes(ats->ctx, ats->window);
    const uint32_t count = static_cast<uint32_t>(span.size());
    const uint32_t root_id = count ? span.front().id : 0u;
    if (is_root_path) elem_id = root_id;
    const A11yNode* an = (elem_id != 0u) ? find_a11y_node(elem_id, ats->ctx, ats->window) : nullptr;
    auto send_reply = [&](DBusMessage* rep) noexcept {
        g_linux_dbus.conn_send(conn, rep, nullptr);
        g_linux_dbus.msg_unref(rep);
        return DBUS_HANDLER_RESULT_HANDLED;
    };

    constexpr const char* table_interface = "org.a11y.atspi.Table";
    constexpr const char* text_interface = "org.a11y.atspi.Text";
    constexpr const char* cell_interface = "org.a11y.atspi.TableCell";
    const bool table = an && a11y_table_role(an->role);
    const bool readable = an && (an->role == A11yRole::TextInput || an->role == A11yRole::CodeEditor || an->role == A11yRole::StaticText);
    auto int_args = [&](int32_t* values, int n) {
        DBusMessageIter args{};
        if (!g_linux_dbus.msg_iter_init(msg, &args)) return false;
        for (int i = 0; i < n; ++i) {
            if (g_linux_dbus.msg_iter_get_arg_type(&args) != 'i') return false;
            g_linux_dbus.msg_iter_get_basic(&args, &values[i]);
            if (i + 1 < n && !g_linux_dbus.msg_iter_next(&args)) return false;
        }
        return !g_linux_dbus.msg_iter_next(&args);
    };
    if (g_linux_dbus.msg_is_call(msg, "org.freedesktop.DBus.Properties", "Get")) {
        DBusMessageIter arg = {};
        const char* iface = nullptr;
        const char* prop = nullptr;
        if (g_linux_dbus.msg_iter_init(msg, &arg) && g_linux_dbus.msg_iter_get_arg_type(&arg) == 's') {
            g_linux_dbus.msg_iter_get_basic(&arg, &iface);
            if (g_linux_dbus.msg_iter_next(&arg) && g_linux_dbus.msg_iter_get_arg_type(&arg) == 's') {
                g_linux_dbus.msg_iter_get_basic(&arg, &prop);
            }
        }
        if (iface && prop) {
            if (DBusMessage* rep = g_linux_dbus.msg_new_return(msg)) {
                DBusMessageIter it = {}, var = {};
                g_linux_dbus.msg_iter_init_append(rep, &it);
                if (std::strcmp(iface, "org.a11y.atspi.Accessible") == 0) {
                    if (std::strcmp(prop, "Name") == 0) {
                        char name_buf[512];
                        char* heap_name = nullptr;
                        const char* p = name_buf;
                        const Str lbl = an ? an->label : Str{};
                        if (!lbl.chars || lbl.length == 0u) {
                            name_buf[0] = '\0';
                        } else if (lbl.length < sizeof(name_buf)) {
                            std::memcpy(name_buf, lbl.chars, lbl.length);
                            name_buf[lbl.length] = '\0';
                        } else {
                            heap_name = static_cast<char*>(std::malloc(size_t(lbl.length) + 1u));
                            if (heap_name) {
                                std::memcpy(heap_name, lbl.chars, lbl.length);
                                heap_name[lbl.length] = '\0';
                                p = heap_name;
                            } else {
                                linux_atspi_fill_cstr(lbl, name_buf, sizeof(name_buf));
                            }
                        }
                        if (g_linux_dbus.msg_iter_open_container(&it, 'v', "s", &var)) {
                            g_linux_dbus.msg_iter_append_basic(&var, 's', &p);
                            g_linux_dbus.msg_iter_close_container(&it, &var);
                        }
                        const DBusHandlerResult res = send_reply(rep);
                        std::free(heap_name);
                        return res;
                    }
                    if (std::strcmp(prop, "Description") == 0 || std::strcmp(prop, "Locale") == 0) {
                        const char* empty = "";
                        if (g_linux_dbus.msg_iter_open_container(&it, 'v', "s", &var)) {
                            g_linux_dbus.msg_iter_append_basic(&var, 's', &empty);
                            g_linux_dbus.msg_iter_close_container(&it, &var);
                        }
                        return send_reply(rep);
                    }
                    if (std::strcmp(prop, "ChildCount") == 0) {
                        int32_t cc = 0;
                        if (an) {
                            for (uint32_t ci = an->first_child_idx; ci < count; ci = span[ci].next_sibling_idx) ++cc;
                        }
                        if (g_linux_dbus.msg_iter_open_container(&it, 'v', "i", &var)) {
                            g_linux_dbus.msg_iter_append_basic(&var, 'i', &cc);
                            g_linux_dbus.msg_iter_close_container(&it, &var);
                        }
                        return send_reply(rep);
                    }
                    if (std::strcmp(prop, "Parent") == 0) {
                        char ppath[64] = "/org/a11y/atspi/null";
                        const char* pbus = "";
                        if (an && an->parent_id != 0u && elem_id != root_id) {
                            linux_atspi_format_path(ppath, sizeof(ppath), an->parent_id, root_id);
                            pbus = ats->unique_name;
                        }
                        if (g_linux_dbus.msg_iter_open_container(&it, 'v', "(so)", &var)) {
                            linux_atspi_append_ref(&var, pbus, ppath);
                            g_linux_dbus.msg_iter_close_container(&it, &var);
                        }
                        return send_reply(rep);
                    }
                } else if (std::strcmp(iface, "org.a11y.atspi.Value") == 0) {
                    double val = 0.0;
                    if (std::strcmp(prop, "CurrentValue") == 0) val = an ? static_cast<double>(an->value_num) : 0.0;
                    else if (std::strcmp(prop, "MinimumValue") == 0) val = an ? static_cast<double>(an->min_value) : 0.0;
                    else if (std::strcmp(prop, "MaximumValue") == 0) val = an ? static_cast<double>(an->max_value) : 0.0;
                    else if (std::strcmp(prop, "MinimumIncrement") == 0) val = 1.0;
                    if (g_linux_dbus.msg_iter_open_container(&it, 'v', "d", &var)) {
                        g_linux_dbus.msg_iter_append_basic(&var, 'd', &val);
                        g_linux_dbus.msg_iter_close_container(&it, &var);
                    }
                    return send_reply(rep);
                } else if (an && !std::strcmp(iface, cell_interface)) {
                    const auto pos = a11y_table_position(span, *an);
                    if (pos.column >= 0 && !std::strcmp(prop, "Position")) {
                        DBusMessageIter pair{};
                        g_linux_dbus.msg_iter_open_container(&it, 'v', "(ii)", &var);
                        g_linux_dbus.msg_iter_open_container(&var, 'r', nullptr, &pair);
                        g_linux_dbus.msg_iter_append_basic(&pair, 'i', &pos.row);
                        g_linux_dbus.msg_iter_append_basic(&pair, 'i', &pos.column);
                        g_linux_dbus.msg_iter_close_container(&var, &pair);
                        g_linux_dbus.msg_iter_close_container(&it, &var);
                        return send_reply(rep);
                    }
                    if (pos.column >= 0 && !std::strcmp(prop, "Table")) {
                        char target[64];
                        linux_atspi_format_path(target, sizeof(target), pos.table_id, root_id);
                        g_linux_dbus.msg_iter_open_container(&it, 'v', "(so)", &var);
                        linux_atspi_append_ref(&var, ats->unique_name, target);
                        g_linux_dbus.msg_iter_close_container(&it, &var);
                        return send_reply(rep);
                    }
                    if (pos.column >= 0 && (!std::strcmp(prop, "ColumnSpan") || !std::strcmp(prop, "RowSpan"))) {
                        const int32_t one = 1;
                        g_linux_dbus.msg_iter_open_container(&it, 'v', "i", &var);
                        g_linux_dbus.msg_iter_append_basic(&var, 'i', &one);
                        g_linux_dbus.msg_iter_close_container(&it, &var);
                        return send_reply(rep);
                    }
                } else if ((table && std::strcmp(iface, table_interface) == 0 &&
                            (!std::strcmp(prop, "NRows") || !std::strcmp(prop, "NColumns"))) ||
                           (readable && std::strcmp(iface, text_interface) == 0 &&
                            (!std::strcmp(prop, "CharacterCount") || !std::strcmp(prop, "CaretOffset")))) {
                    int32_t v = 0;
                    if (table) {
                        int rows, cols;
                        a11y_table_size(span, *an, rows, cols);
                        v = !std::strcmp(prop, "NRows") ? rows : cols;
                    } else {
                        PodBuf<char> scratch{};
                        const auto text = native_a11y_text(*ats->ctx, ats->claimed->ui, *an, A11yTextUnit::Scalar, scratch);
                        v = static_cast<int32_t>(!std::strcmp(prop, "CaretOffset") ? text.cursor :
                            a11y_text_offset(text.value, text.value.length, A11yTextUnit::Scalar));
                        scratch.destroy();
                    }
                    if (g_linux_dbus.msg_iter_open_container(&it, 'v', "i", &var)) {
                        g_linux_dbus.msg_iter_append_basic(&var, 'i', &v);
                        g_linux_dbus.msg_iter_close_container(&it, &var);
                    }
                    return send_reply(rep);
                }
                g_linux_dbus.msg_unref(rep);
            }
        }
        return DBUS_HANDLER_RESULT_NOT_YET_HANDLED;
    }

    if (g_linux_dbus.msg_is_call(msg, "org.freedesktop.DBus.Properties", "Set")) {
        DBusMessageIter arg = {};
        const char* iface = nullptr;
        const char* prop = nullptr;
        if (g_linux_dbus.msg_iter_init(msg, &arg) && g_linux_dbus.msg_iter_get_arg_type(&arg) == 's') {
            g_linux_dbus.msg_iter_get_basic(&arg, &iface);
            if (g_linux_dbus.msg_iter_next(&arg) && g_linux_dbus.msg_iter_get_arg_type(&arg) == 's') {
                g_linux_dbus.msg_iter_get_basic(&arg, &prop);
                if (iface && prop && std::strcmp(iface, "org.a11y.atspi.Value") == 0 &&
                    std::strcmp(prop, "CurrentValue") == 0 && g_linux_dbus.msg_iter_next(&arg) &&
                    g_linux_dbus.msg_iter_get_arg_type(&arg) == 'v')
                {
                    DBusMessageIter sub = {};
                    g_linux_dbus.msg_iter_recurse(&arg, &sub);
                    if (g_linux_dbus.msg_iter_get_arg_type(&sub) == 'd') {
                        double val = 0.0;
                        g_linux_dbus.msg_iter_get_basic(&sub, &val);
                        (void)perform_a11y_action(elem_id, A11yAction::SetValue, static_cast<float>(val), {}, ats->ctx, ats->window);
                        if (DBusMessage* rep = g_linux_dbus.msg_new_return(msg)) return send_reply(rep);
                    }
                }
            }
        }
        return DBUS_HANDLER_RESULT_NOT_YET_HANDLED;
    }

    if (g_linux_dbus.msg_is_call(msg, "org.a11y.atspi.Accessible", "GetRole")) {
        const auto pos = an ? a11y_table_position(span, *an) : A11yTablePosition{};
        const uint32_t role = pos.column >= 0 ? 56u : pos.row >= 0 ? 90u : an ? etch_to_atspi_role(an->role) : 0u;
        if (DBusMessage* rep = g_linux_dbus.msg_new_return(msg)) {
            DBusMessageIter it = {};
            g_linux_dbus.msg_iter_init_append(rep, &it);
            g_linux_dbus.msg_iter_append_basic(&it, 'u', &role);
            return send_reply(rep);
        }
        return DBUS_HANDLER_RESULT_HANDLED;
    }
    if (g_linux_dbus.msg_is_call(msg, "org.a11y.atspi.Accessible", "GetRoleName")) {
        const auto pos = an ? a11y_table_position(span, *an) : A11yTablePosition{};
        const char* rname = pos.column >= 0 ? "table cell" : pos.row >= 0 ? "table row" : an ? etch_to_atspi_role_name(an->role) : "invalid";
        if (DBusMessage* rep = g_linux_dbus.msg_new_return(msg)) {
            DBusMessageIter it = {};
            g_linux_dbus.msg_iter_init_append(rep, &it);
            g_linux_dbus.msg_iter_append_basic(&it, 's', &rname);
            return send_reply(rep);
        }
        return DBUS_HANDLER_RESULT_HANDLED;
    }
    if (g_linux_dbus.msg_is_call(msg, "org.a11y.atspi.Accessible", "GetChildAtIndex")) {
        int32_t req_idx = -1;
        DBusMessageIter arg = {};
        if (g_linux_dbus.msg_iter_init(msg, &arg) && g_linux_dbus.msg_iter_get_arg_type(&arg) == 'i') {
            g_linux_dbus.msg_iter_get_basic(&arg, &req_idx);
        }
        char cpath[64] = "/org/a11y/atspi/null";
        const char* cbus = "";
        if (an && req_idx >= 0) {
            int32_t cur = 0;
            for (uint32_t ci = an->first_child_idx; ci < count; ci = span[ci].next_sibling_idx) {
                if (cur == req_idx) {
                    linux_atspi_format_path(cpath, sizeof(cpath), span[ci].id, root_id);
                    cbus = ats->unique_name;
                    break;
                }
                ++cur;
            }
        }
        if (DBusMessage* rep = g_linux_dbus.msg_new_return(msg)) {
            DBusMessageIter it = {};
            g_linux_dbus.msg_iter_init_append(rep, &it);
            linux_atspi_append_ref(&it, cbus, cpath);
            return send_reply(rep);
        }
        return DBUS_HANDLER_RESULT_HANDLED;
    }
    if (g_linux_dbus.msg_is_call(msg, "org.a11y.atspi.Accessible", "GetChildren")) {
        if (DBusMessage* rep = g_linux_dbus.msg_new_return(msg)) {
            DBusMessageIter it = {}, arr = {};
            g_linux_dbus.msg_iter_init_append(rep, &it);
            if (g_linux_dbus.msg_iter_open_container(&it, 'a', "(so)", &arr)) {
                if (an) {
                    for (uint32_t ci = an->first_child_idx; ci < count; ci = span[ci].next_sibling_idx) {
                        char cpath[64];
                        linux_atspi_format_path(cpath, sizeof(cpath), span[ci].id, root_id);
                        linux_atspi_append_ref(&arr, ats->unique_name, cpath);
                    }
                }
                g_linux_dbus.msg_iter_close_container(&it, &arr);
            }
            return send_reply(rep);
        }
        return DBUS_HANDLER_RESULT_HANDLED;
    }
    if (g_linux_dbus.msg_is_call(msg, "org.a11y.atspi.Accessible", "GetIndexInParent")) {
        int32_t idx_in_parent = -1;
        if (an && an->parent_id != 0u) {
            if (const A11yNode* parent = find_a11y_node(an->parent_id, ats->ctx, ats->window)) {
                int32_t cur = 0;
                for (uint32_t ci = parent->first_child_idx; ci < count; ci = span[ci].next_sibling_idx) {
                    if (span[ci].id == elem_id) { idx_in_parent = cur; break; }
                    ++cur;
                }
            }
        }
        if (DBusMessage* rep = g_linux_dbus.msg_new_return(msg)) {
            DBusMessageIter it = {};
            g_linux_dbus.msg_iter_init_append(rep, &it);
            g_linux_dbus.msg_iter_append_basic(&it, 'i', &idx_in_parent);
            return send_reply(rep);
        }
        return DBUS_HANDLER_RESULT_HANDLED;
    }
    if (g_linux_dbus.msg_is_call(msg, "org.a11y.atspi.Accessible", "GetState")) {
        // The AT-SPI wire state set uses two 32-bit words, indexed by AtspiStateType.
        uint32_t words[2] = {0u, 0u};
        if (an) {
            auto set_bit = [&](uint32_t b) noexcept { words[b >> 5] |= (1u << (b & 31u)); };
            set_bit(25u); // SHOWING
            set_bit(30u); // VISIBLE
            if ((an->state_flags & A11yState_Disabled) == 0u) {
                set_bit(8u); // ENABLED
                set_bit(24u); // SENSITIVE
            }
            if ((an->actions_mask & a11y_action_bit(A11yAction::Focus)) != 0u) set_bit(11u); // FOCUSABLE
            if ((an->state_flags & A11yState_Focused) != 0u) set_bit(12u); // FOCUSED
            if (an->role == A11yRole::Checkbox || an->role == A11yRole::Switch || an->role == A11yRole::Radio)
                set_bit(41u); // CHECKABLE
            if (an->state_flags & A11yState_Mixed) set_bit(32u); // INDETERMINATE
            if ((an->state_flags & A11yState_Checked) != 0u) set_bit(4u); // CHECKED
            if ((an->state_flags & A11yState_Expanded) != 0u) set_bit(10u); // EXPANDED
            if ((an->state_flags & A11yState_Pressed) != 0u) set_bit(20u); // PRESSED
            if ((an->state_flags & A11yState_Selected) != 0u) set_bit(23u); // SELECTED
            if ((an->state_flags & A11yState_Busy) != 0u) set_bit(3u); // BUSY
            if ((an->state_flags & A11yState_Invalid) != 0u) set_bit(36u); // INVALID_ENTRY
            if ((an->role == A11yRole::TextInput || an->role == A11yRole::CodeEditor) &&
                (an->state_flags & A11yState_ReadOnly) == 0u)
            {
                set_bit(7u); // EDITABLE
            }
        }
        if (DBusMessage* rep = g_linux_dbus.msg_new_return(msg)) {
            DBusMessageIter it = {}, arr = {};
            g_linux_dbus.msg_iter_init_append(rep, &it);
            if (g_linux_dbus.msg_iter_open_container(&it, 'a', "u", &arr)) {
                g_linux_dbus.msg_iter_append_basic(&arr, 'u', &words[0]);
                g_linux_dbus.msg_iter_append_basic(&arr, 'u', &words[1]);
                g_linux_dbus.msg_iter_close_container(&it, &arr);
            }
            return send_reply(rep);
        }
        return DBUS_HANDLER_RESULT_HANDLED;
    }
    if (g_linux_dbus.msg_is_call(msg, "org.a11y.atspi.Accessible", "GetInterfaces")) {
        if (DBusMessage* rep = g_linux_dbus.msg_new_return(msg)) {
            DBusMessageIter it = {}, arr = {};
            g_linux_dbus.msg_iter_init_append(rep, &it);
            if (g_linux_dbus.msg_iter_open_container(&it, 'a', "s", &arr)) {
                const char* i_acc = "org.a11y.atspi.Accessible";
                const char* i_cmp = "org.a11y.atspi.Component";
                g_linux_dbus.msg_iter_append_basic(&arr, 's', &i_acc);
                g_linux_dbus.msg_iter_append_basic(&arr, 's', &i_cmp);
                constexpr uint32_t kAtspiActionBits =
                    a11y_action_bit(A11yAction::Press) |
                    a11y_action_bit(A11yAction::ScrollUp) |
                    a11y_action_bit(A11yAction::ScrollDown);
                if (an && (an->actions_mask & kAtspiActionBits) != 0u) {
                    const char* i_act = "org.a11y.atspi.Action";
                    g_linux_dbus.msg_iter_append_basic(&arr, 's', &i_act);
                }
                if (an && (an->role == A11yRole::Slider || an->role == A11yRole::SpinButton || an->role == A11yRole::ProgressBar)) {
                    const char* i_val = "org.a11y.atspi.Value";
                    g_linux_dbus.msg_iter_append_basic(&arr, 's', &i_val);
                }
                if (an && a11y_table_position(span, *an).column >= 0) g_linux_dbus.msg_iter_append_basic(&arr, 's', &cell_interface);
                if (table) g_linux_dbus.msg_iter_append_basic(&arr, 's', &table_interface);
                if (readable) {
                    const char* i_txt = "org.a11y.atspi.Text";
                    g_linux_dbus.msg_iter_append_basic(&arr, 's', &i_txt);
                }
                g_linux_dbus.msg_iter_close_container(&it, &arr);
            }
            return send_reply(rep);
        }
        return DBUS_HANDLER_RESULT_HANDLED;
    }
    if (g_linux_dbus.msg_is_call(msg, "org.a11y.atspi.Accessible", "GetApplication")) {
        if (DBusMessage* rep = g_linux_dbus.msg_new_return(msg)) {
            DBusMessageIter it = {};
            g_linux_dbus.msg_iter_init_append(rep, &it);
            linux_atspi_append_ref(&it, ats->unique_name, "/org/a11y/atspi/accessible/root");
            return send_reply(rep);
        }
        return DBUS_HANDLER_RESULT_HANDLED;
    }
    if (g_linux_dbus.msg_is_call(msg, "org.a11y.atspi.Component", "GetExtents")) {
        uint32_t coord_type = 0u;
        DBusMessageIter arg = {};
        if (g_linux_dbus.msg_iter_init(msg, &arg) && g_linux_dbus.msg_iter_get_arg_type(&arg) == 'u') {
            g_linux_dbus.msg_iter_get_basic(&arg, &coord_type);
        }
        int32_t rx = 0, ry = 0, rw = 0, rh = 0;
        if (an) linux_atspi_node_extents(ats->ctx, ats->window, *an, &rx, &ry, &rw, &rh, coord_type);
        if (DBusMessage* rep = g_linux_dbus.msg_new_return(msg)) {
            DBusMessageIter it = {}, st = {};
            g_linux_dbus.msg_iter_init_append(rep, &it);
            if (g_linux_dbus.msg_iter_open_container(&it, 'r', nullptr, &st)) {
                g_linux_dbus.msg_iter_append_basic(&st, 'i', &rx);
                g_linux_dbus.msg_iter_append_basic(&st, 'i', &ry);
                g_linux_dbus.msg_iter_append_basic(&st, 'i', &rw);
                g_linux_dbus.msg_iter_append_basic(&st, 'i', &rh);
                g_linux_dbus.msg_iter_close_container(&it, &st);
            }
            return send_reply(rep);
        }
        return DBUS_HANDLER_RESULT_HANDLED;
    }
    if (g_linux_dbus.msg_is_call(msg, "org.a11y.atspi.Component", "Contains")) {
        int32_t px = 0, py = 0;
        uint32_t coord_type = 0u;
        DBusMessageIter arg = {};
        if (g_linux_dbus.msg_iter_init(msg, &arg) && g_linux_dbus.msg_iter_get_arg_type(&arg) == 'i') {
            g_linux_dbus.msg_iter_get_basic(&arg, &px);
            if (g_linux_dbus.msg_iter_next(&arg) && g_linux_dbus.msg_iter_get_arg_type(&arg) == 'i') {
                g_linux_dbus.msg_iter_get_basic(&arg, &py);
                if (g_linux_dbus.msg_iter_next(&arg) && g_linux_dbus.msg_iter_get_arg_type(&arg) == 'u') {
                    g_linux_dbus.msg_iter_get_basic(&arg, &coord_type);
                }
            }
        }
        uint32_t inside = 0u;
        if (an) {
            int32_t rx = 0, ry = 0, rw = 0, rh = 0;
            linux_atspi_node_extents(ats->ctx, ats->window, *an, &rx, &ry, &rw, &rh, coord_type);
            inside = (px >= rx && py >= ry && px < rx + rw && py < ry + rh) ? 1u : 0u;
        }
        if (DBusMessage* rep = g_linux_dbus.msg_new_return(msg)) {
            DBusMessageIter it = {};
            g_linux_dbus.msg_iter_init_append(rep, &it);
            g_linux_dbus.msg_iter_append_basic(&it, 'b', &inside);
            return send_reply(rep);
        }
        return DBUS_HANDLER_RESULT_HANDLED;
    }
    const auto collect_atspi_actions = [](const A11yNode* node, A11yAction (&acts)[3], const char* (&names)[3]) noexcept -> int32_t {
        int32_t n = 0;
        if (!node) return 0;
        if ((node->actions_mask & a11y_action_bit(A11yAction::Press)) != 0u) {
            acts[n] = A11yAction::Press;
            names[n++] = "press";
        }
        if ((node->actions_mask & a11y_action_bit(A11yAction::ScrollUp)) != 0u) {
            acts[n] = A11yAction::ScrollUp;
            names[n++] = "scroll_up";
        }
        if ((node->actions_mask & a11y_action_bit(A11yAction::ScrollDown)) != 0u) {
            acts[n] = A11yAction::ScrollDown;
            names[n++] = "scroll_down";
        }
        return n;
    };
    if (g_linux_dbus.msg_is_call(msg, "org.a11y.atspi.Action", "DoAction")) {
        int32_t action_idx = 0;
        DBusMessageIter arg = {};
        if (g_linux_dbus.msg_iter_init(msg, &arg) && g_linux_dbus.msg_iter_get_arg_type(&arg) == 'i') {
            g_linux_dbus.msg_iter_get_basic(&arg, &action_idx);
        }
        A11yAction acts[3] = {};
        const char* names[3] = {};
        const int32_t nact = collect_atspi_actions(an, acts, names);
        const uint32_t ok = (action_idx >= 0 && action_idx < nact &&
            perform_a11y_action(elem_id, acts[action_idx], 0.0f, {}, ats->ctx, ats->window)) ? 1u : 0u;
        if (DBusMessage* rep = g_linux_dbus.msg_new_return(msg)) {
            DBusMessageIter it = {};
            g_linux_dbus.msg_iter_init_append(rep, &it);
            g_linux_dbus.msg_iter_append_basic(&it, 'b', &ok);
            return send_reply(rep);
        }
        return DBUS_HANDLER_RESULT_HANDLED;
    }
    if (g_linux_dbus.msg_is_call(msg, "org.a11y.atspi.Action", "GetNActions")) {
        A11yAction acts[3] = {};
        const char* names[3] = {};
        const int32_t nact = collect_atspi_actions(an, acts, names);
        if (DBusMessage* rep = g_linux_dbus.msg_new_return(msg)) {
            DBusMessageIter it = {};
            g_linux_dbus.msg_iter_init_append(rep, &it);
            g_linux_dbus.msg_iter_append_basic(&it, 'i', &nact);
            return send_reply(rep);
        }
        return DBUS_HANDLER_RESULT_HANDLED;
    }
    if (g_linux_dbus.msg_is_call(msg, "org.a11y.atspi.Action", "GetName")) {
        int32_t action_idx = 0;
        DBusMessageIter arg = {};
        if (g_linux_dbus.msg_iter_init(msg, &arg) && g_linux_dbus.msg_iter_get_arg_type(&arg) == 'i') {
            g_linux_dbus.msg_iter_get_basic(&arg, &action_idx);
        }
        A11yAction acts[3] = {};
        const char* names[3] = {};
        const int32_t nact = collect_atspi_actions(an, acts, names);
        const char* act_name = (action_idx >= 0 && action_idx < nact) ? names[action_idx] : "";
        if (DBusMessage* rep = g_linux_dbus.msg_new_return(msg)) {
            DBusMessageIter it = {};
            g_linux_dbus.msg_iter_init_append(rep, &it);
            g_linux_dbus.msg_iter_append_basic(&it, 's', &act_name);
            return send_reply(rep);
        }
        return DBUS_HANDLER_RESULT_HANDLED;
    }
    if (g_linux_dbus.msg_is_call(msg, "org.a11y.atspi.Component", "GrabFocus")) {
        const uint32_t ok = perform_a11y_action(elem_id, A11yAction::Focus, 0.0f, {}, ats->ctx, ats->window) ? 1u : 0u;
        if (DBusMessage* rep = g_linux_dbus.msg_new_return(msg)) {
            DBusMessageIter it = {};
            g_linux_dbus.msg_iter_init_append(rep, &it);
            g_linux_dbus.msg_iter_append_basic(&it, 'b', &ok);
            return send_reply(rep);
        }
        return DBUS_HANDLER_RESULT_HANDLED;
    }
    if (an && g_linux_dbus.msg_is_call(msg, cell_interface, "GetRowColumnSpan")) {
        const auto pos = a11y_table_position(span, *an);
        DBusMessage* rep = g_linux_dbus.msg_new_return(msg);
        if (!rep) return DBUS_HANDLER_RESULT_NEED_MEMORY;
        DBusMessageIter it{};
        g_linux_dbus.msg_iter_init_append(rep, &it);
        const int32_t found = pos.column >= 0;
        g_linux_dbus.msg_iter_append_basic(&it, 'b', &found);
        g_linux_dbus.msg_iter_append_basic(&it, 'i', &pos.row);
        g_linux_dbus.msg_iter_append_basic(&it, 'i', &pos.column);
        g_linux_dbus.msg_iter_append_basic(&it, 'i', &found);
        g_linux_dbus.msg_iter_append_basic(&it, 'i', &found);
        return send_reply(rep);
    }
    if (table) {
        const bool cell = g_linux_dbus.msg_is_call(msg, table_interface, "GetAccessibleAt");
        const bool index = g_linux_dbus.msg_is_call(msg, table_interface, "GetIndexAt");
        const bool row = g_linux_dbus.msg_is_call(msg, table_interface, "GetRowAtIndex");
        const bool col = g_linux_dbus.msg_is_call(msg, table_interface, "GetColumnAtIndex");
        const bool extent = g_linux_dbus.msg_is_call(msg, table_interface, "GetRowExtentAt") ||
                            g_linux_dbus.msg_is_call(msg, table_interface, "GetColumnExtentAt");
        if (cell || index || row || col || extent) {
            int rows, cols;
            a11y_table_size(span, *an, rows, cols);
            int32_t coords[2]{};
            if (!int_args(coords, row || col ? 1 : 2)) return DBUS_HANDLER_RESULT_NOT_YET_HANDLED;
            if (row || col) {
                const int flat = coords[0];
                coords[0] = flat >= 0 && cols ? flat / cols : -1;
                coords[1] = flat >= 0 && cols ? flat % cols : -1;
            }
            const auto r = a11y_child_at(span, *an, static_cast<uint32_t>(coords[0]));
            const auto c = r < count ? a11y_child_at(span, span[r], static_cast<uint32_t>(coords[1])) : UINT32_MAX;
            DBusMessage* rep = g_linux_dbus.msg_new_return(msg);
            if (!rep) return DBUS_HANDLER_RESULT_NEED_MEMORY;
            DBusMessageIter it{};
            g_linux_dbus.msg_iter_init_append(rep, &it);
            if (cell) {
                char target[64]{};
                if (c < count) linux_atspi_format_path(target, sizeof(target), span[c].id, root_id);
                linux_atspi_append_ref(&it, c < count ? ats->unique_name : "", target);
            } else {
                const int64_t flat = static_cast<int64_t>(coords[0]) * cols + coords[1];
                const int32_t result = c >= count ? -1 : extent ? 1 : row ? coords[0] : col ? coords[1] :
                    flat <= INT32_MAX ? static_cast<int32_t>(flat) : -1;
                g_linux_dbus.msg_iter_append_basic(&it, 'i', &result);
            }
            return send_reply(rep);
        }
    }
    if (readable) {
        constexpr const char* methods[] = {"GetText", "GetNSelections", "GetSelection",
            "SetCaretOffset", "AddSelection", "SetSelection", "RemoveSelection"};
        enum { GetText, Count, Get, Caret, Add, Set, Remove };
        int method = 0;
        while (method < static_cast<int>(ETCH_COUNTOF(methods)) &&
               !g_linux_dbus.msg_is_call(msg, text_interface, methods[method])) ++method;
        if (method == ETCH_COUNTOF(methods)) return DBUS_HANDLER_RESULT_NOT_YET_HANDLED;
        constexpr int arity[] = {2, 0, 1, 1, 2, 3, 1};
        int32_t args[3]{};
        if (arity[method] && !int_args(args, arity[method])) return DBUS_HANDLER_RESULT_NOT_YET_HANDLED;
        DBusMessage* rep = g_linux_dbus.msg_new_return(msg);
        if (!rep) return DBUS_HANDLER_RESULT_NEED_MEMORY;
        DBusMessageIter it{};
        g_linux_dbus.msg_iter_init_append(rep, &it);
        PodBuf<char> scratch{};
        constexpr auto unit = A11yTextUnit::Scalar;
        auto& ui = ats->claimed->ui;
        const auto text = native_a11y_text(*ats->ctx, ui, *an, unit, scratch);
        const int selected = text.anchor != text.cursor;
        if (method == GetText) {
            uint32_t first, last = text.value.length;
            const char* out = "";
            char* copy = nullptr;
            if (args[0] >= 0 && a11y_text_byte(text.value, static_cast<uint32_t>(args[0]), unit, first) &&
                (args[1] == -1 || (args[1] >= 0 && a11y_text_byte(text.value, static_cast<uint32_t>(args[1]), unit, last))) && last > first) {
                copy = static_cast<char*>(std::malloc(size_t(last - first) + 1));
                if (!copy) { scratch.destroy(); g_linux_dbus.msg_unref(rep); return DBUS_HANDLER_RESULT_NEED_MEMORY; }
                std::memcpy(copy, text.value.chars + first, last - first);
                copy[last - first] = 0;
                out = copy;
            }
            g_linux_dbus.msg_iter_append_basic(&it, 's', &out);
            std::free(copy);
        } else if (method == Count) {
            g_linux_dbus.msg_iter_append_basic(&it, 'i', &selected);
        } else if (method == Get) {
            const int32_t first = !args[0] && selected ? static_cast<int32_t>(std::min(text.anchor, text.cursor)) : -1;
            const int32_t last = !args[0] && selected ? static_cast<int32_t>(std::max(text.anchor, text.cursor)) : -1;
            g_linux_dbus.msg_iter_append_basic(&it, 'i', &first);
            g_linux_dbus.msg_iter_append_basic(&it, 'i', &last);
        } else {
            const int32_t a = method == Remove ? static_cast<int32_t>(text.cursor) : args[method == Set ? 1 : 0];
            const int32_t c = method == Caret || method == Remove ? a : args[method == Set ? 2 : 1];
            const bool valid = (method != Set && method != Remove) || (!args[0] && selected);
            const int32_t ok = valid && (method != Add || !selected) && a >= 0 && c >= 0 &&
                native_a11y_select(*ats->ctx, ats->window, ui, *an, text, unit, static_cast<uint32_t>(a), static_cast<uint32_t>(c));
            if (ok) {
                linux_atspi_emit_object_signal(conn, elem_id, root_id, "TextCaretMoved", "", c, 0);
                if (a != c || selected) linux_atspi_emit_object_signal(conn, elem_id, root_id, "TextSelectionChanged", "", 0, 0);
                if (elem_id == ats->prev_focus_id) {
                    ats->prev_anchor_byte = text.edit->edit_sel_anchor;
                    ats->prev_cursor_byte = text.edit->edit_cursor;
                }
            }
            g_linux_dbus.msg_iter_append_basic(&it, 'b', &ok);
        }
        scratch.destroy();
        return send_reply(rep);
    }
    return DBUS_HANDLER_RESULT_NOT_YET_HANDLED;
}

} // namespace

void linux_atspi_attach_window(Context* ctx, ClaimedWindowSlot* slot) noexcept {
    if (!ctx || !slot || !slot->window || ctx->headless || !ctx->enable_os_a11y || slot->os_a11y != nullptr) return;
    if (!ensure_linux_dbus_api()) return;
    DBusError err = {};
    g_linux_dbus.error_init(&err);
    DBusConnection* session = g_linux_dbus.bus_get(0, &err); // DBUS_BUS_SESSION = 0
    if (!session || g_linux_dbus.error_is_set(&err)) {
        g_linux_dbus.error_free(&err);
        if (session) g_linux_dbus.conn_unref(session);
        return;
    }
    DBusMessage* req = g_linux_dbus.msg_new_call("org.a11y.Bus", "/org/a11y/bus", "org.a11y.Bus", "GetAddress");
    DBusConnection* a11y_conn = nullptr;
    bool conn_is_private = false;
    if (req) {
        DBusMessage* rep = g_linux_dbus.conn_send_block(session, req, 250, &err);
        g_linux_dbus.msg_unref(req);
        if (rep && !g_linux_dbus.error_is_set(&err)) {
            DBusMessageIter it = {};
            if (g_linux_dbus.msg_iter_init(rep, &it) && g_linux_dbus.msg_iter_get_arg_type(&it) == 's') {
                const char* addr = nullptr;
                g_linux_dbus.msg_iter_get_basic(&it, &addr);
                if (addr && addr[0] != '\0') {
                    if (g_linux_dbus.conn_open_private && g_linux_dbus.conn_close) {
                        a11y_conn = g_linux_dbus.conn_open_private(addr, &err);
                        conn_is_private = (a11y_conn != nullptr);
                    } else {
                        a11y_conn = g_linux_dbus.conn_open(addr, &err);
                    }
                    if (a11y_conn && !g_linux_dbus.error_is_set(&err)) {
                        if (!g_linux_dbus.bus_register(a11y_conn, &err) || g_linux_dbus.error_is_set(&err)) {
                            if (conn_is_private) g_linux_dbus.conn_close(a11y_conn);
                            g_linux_dbus.conn_unref(a11y_conn);
                            a11y_conn = nullptr;
                            conn_is_private = false;
                        }
                    } else if (a11y_conn) {
                        if (conn_is_private) g_linux_dbus.conn_close(a11y_conn);
                        g_linux_dbus.conn_unref(a11y_conn);
                        a11y_conn = nullptr;
                        conn_is_private = false;
                    }
                }
            }
            g_linux_dbus.msg_unref(rep);
        }
        g_linux_dbus.error_free(&err);
    }
    g_linux_dbus.conn_unref(session);
    if (!a11y_conn) return;

    auto* ats = static_cast<LinuxAtSpiSlot*>(std::calloc(1u, sizeof(LinuxAtSpiSlot)));
    if (!ats) {
        if (conn_is_private) g_linux_dbus.conn_close(a11y_conn);
        g_linux_dbus.conn_unref(a11y_conn);
        return;
    }
    ats->ctx = ctx;
    ats->claimed = slot;
    ats->window = slot->window;
    ats->a11y_conn = a11y_conn;
    ats->is_private = conn_is_private;
    if (const char* uname = g_linux_dbus.bus_get_unique_name(a11y_conn)) {
        std::snprintf(ats->unique_name, sizeof(ats->unique_name), "%s", uname);
    }
    g_linux_dbus.conn_add_filter(a11y_conn, linux_atspi_filter, ats, nullptr);
    if (ats->unique_name[0] != '\0') {
        if (DBusMessage* embed = g_linux_dbus.msg_new_call(
                "org.a11y.atspi.Registry", "/org/a11y/atspi/accessible/root",
                "org.a11y.atspi.Socket", "Embed"))
        {
            DBusMessageIter it = {};
            g_linux_dbus.msg_iter_init_append(embed, &it);
            linux_atspi_append_ref(&it, ats->unique_name, "/org/a11y/atspi/accessible/root");
            g_linux_dbus.conn_send(a11y_conn, embed, nullptr);
            g_linux_dbus.msg_unref(embed);
            g_linux_dbus.conn_flush(a11y_conn);
        }
    }
    slot->os_a11y = ats;
}

void linux_atspi_detach_window(ClaimedWindowSlot* slot) noexcept {
    if (!slot || !slot->os_a11y) return;
    auto* ats = static_cast<LinuxAtSpiSlot*>(slot->os_a11y);
    slot->os_a11y = nullptr;
    if (ats->a11y_conn && g_linux_dbus.ok) {
        g_linux_dbus.conn_remove_filter(ats->a11y_conn, linux_atspi_filter, ats);
        if (ats->is_private && g_linux_dbus.conn_close) {
            g_linux_dbus.conn_close(ats->a11y_conn);
        }
        g_linux_dbus.conn_unref(ats->a11y_conn);
    }
    std::free(ats);
}

void linux_atspi_notify_commit(Context* ctx, ClaimedWindowSlot* slot) noexcept {
    if (!ctx || !slot || !slot->os_a11y) return;
    auto* ats = static_cast<LinuxAtSpiSlot*>(slot->os_a11y);
    if (!ats->a11y_conn || !g_linux_dbus.ok) return;
    if (!slot->ui.a11y_ever_queried && !slot->ui.a11y_announce_dirty) {
        linux_atspi_drain_conn(ats->a11y_conn);
        return;
    }
    const auto span = frame_a11y_nodes(ctx, slot->window);
    const uint32_t count = static_cast<uint32_t>(span.size());
    const uint32_t root_id = (count > 0u) ? span[0].id : 0u;
    uint64_t sh = 14695981039346656037ULL ^ count;
    sh *= 1099511628211ULL;
    for (uint32_t i = 0u; i < count; ++i) {
        sh ^= span[i].id;
        sh *= 1099511628211ULL;
        sh ^= span[i].parent_id;
        sh *= 1099511628211ULL;
        sh ^= static_cast<uint8_t>(span[i].role);
        sh *= 1099511628211ULL;
    }
    if (ats->has_prev_snapshot && sh != ats->prev_struct_hash && count > 0u) {
        linux_atspi_emit_object_signal(ats->a11y_conn, root_id, root_id, "ChildrenChanged", "add", 0, 0);
    }
    ats->prev_struct_hash = sh;
    ats->has_prev_snapshot = true;

    const uint32_t focus_id = slot->ui.focus_id;
    const bool focus_changed = focus_id != ats->prev_focus_id;
    if (focus_changed) {
        if (ats->prev_focus_id != 0u) {
            linux_atspi_emit_object_signal(ats->a11y_conn, ats->prev_focus_id, root_id, "StateChanged", "focused", 0, 0);
        }
        ats->prev_focus_id = focus_id;
        if (focus_id != 0u) {
            linux_atspi_emit_object_signal(ats->a11y_conn, focus_id, root_id, "StateChanged", "focused", 1, 0);
        }
    }
    if (focus_id) {
        const auto* state = state_map_find(&slot->ui.states, focus_id);
        const auto* edit = state ? state->cold : nullptr;
        if (edit && edit->sel_text_epoch == ctx->arena_epoch &&
            (focus_changed || ats->prev_anchor_byte != edit->edit_sel_anchor || ats->prev_cursor_byte != edit->edit_cursor)) {
            const bool range_changed = ats->prev_anchor_byte != ats->prev_cursor_byte || edit->edit_sel_anchor != edit->edit_cursor;
            const auto* node = find_a11y_node(focus_id, ctx, slot->window);
            if (node && (node->role == A11yRole::TextInput || node->role == A11yRole::CodeEditor)) {
                PodBuf<char> scratch{};
                const auto text = native_a11y_text(*ctx, slot->ui, *node, A11yTextUnit::Scalar, scratch);
                linux_atspi_emit_object_signal(ats->a11y_conn, focus_id, root_id, "TextCaretMoved", "", static_cast<int32_t>(text.cursor), 0);
                if (range_changed) linux_atspi_emit_object_signal(ats->a11y_conn, focus_id, root_id, "TextSelectionChanged", "", 0, 0);
                scratch.destroy();
            }
            ats->prev_anchor_byte = edit->edit_sel_anchor;
            ats->prev_cursor_byte = edit->edit_cursor;
        }
    }
    if (slot->ui.a11y_announce_dirty) {
        if (count > 0u && slot->ui.a11y_announce_len > 0u) {
            const int32_t politeness = (slot->ui.a11y_announce_priority == A11yLiveMode::Assertive) ? 2 : 1;
            linux_atspi_emit_announcement(ats->a11y_conn, root_id, root_id, slot->ui.a11y_announce_buf, politeness);
        }
        slot->ui.a11y_announce_dirty = false;
    }
    linux_atspi_drain_conn(ats->a11y_conn);
}

bool linux_atspi_pump_events(Context* ctx) noexcept {
    if (!ctx || ctx->headless || !ctx->enable_os_a11y || !g_linux_dbus.ok) return false;
    bool any_attached = false;
    for (uint32_t i = 0u; i < ctx->claimed_window_cap; ++i) {
        ClaimedWindowSlot* slot = ctx->claimed_windows[i];
        if (!slot || !slot->os_a11y) continue;
        auto* ats = static_cast<LinuxAtSpiSlot*>(slot->os_a11y);
        if (!ats->a11y_conn) continue;
        any_attached = true;
        linux_atspi_drain_conn(ats->a11y_conn);
    }
    return any_attached;
}

}
#else
namespace etch {
bool linux_atspi_pump_events(Context*) noexcept { return false; }
} // namespace etch
#endif
