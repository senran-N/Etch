// Etch Benchmark Suite — Apples-to-apples native GPU UI performance benchmark
// aligned with mygo.run/benchmarks and huacnlee/gui-bench scenarios.
// Public-API only, Orthodox C++20 (zero STL heap containers, zero exceptions/RTTI).

#include <etch/etch.h>
#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <psapi.h>
#else
#include <sys/resource.h>
#include <unistd.h>
#ifdef __APPLE__
#include <mach/mach.h>
#endif
#endif

namespace {

using namespace etch;

double now_ms() noexcept {
    return static_cast<double>(SDL_GetTicksNS()) / 1e6;
}

double os_process_cpu_ms() noexcept {
#ifdef _WIN32
    FILETIME creation = {}, exit_t = {}, kernel = {}, user = {};
    if (!GetProcessTimes(GetCurrentProcess(), &creation, &exit_t, &kernel, &user)) return 0.0;
    ULARGE_INTEGER k = {}, u = {};
    k.LowPart = kernel.dwLowDateTime;
    k.HighPart = kernel.dwHighDateTime;
    u.LowPart = user.dwLowDateTime;
    u.HighPart = user.dwHighDateTime;
    return static_cast<double>(k.QuadPart + u.QuadPart) / 10000.0; // 100ns ticks -> ms
#else
    struct rusage ru = {};
    if (getrusage(RUSAGE_SELF, &ru) != 0) return 0.0;
    const double u = static_cast<double>(ru.ru_utime.tv_sec) * 1000.0 + static_cast<double>(ru.ru_utime.tv_usec) / 1000.0;
    const double s = static_cast<double>(ru.ru_stime.tv_sec) * 1000.0 + static_cast<double>(ru.ru_stime.tv_usec) / 1000.0;
    return u + s;
#endif
}

void os_process_memory_mb(double* out_ws_mb, double* out_commit_mb) noexcept {
    double ws = 0.0;
    double commit = 0.0;
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS_EX pmc = {};
    pmc.cb = sizeof(pmc);
    if (GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pmc), sizeof(pmc))) {
        ws = static_cast<double>(pmc.WorkingSetSize) / (1024.0 * 1024.0);
        commit = static_cast<double>(pmc.PrivateUsage) / (1024.0 * 1024.0);
    }
#elif defined(__APPLE__)
    mach_task_basic_info info = {};
    mach_msg_type_number_t count = MACH_TASK_BASIC_INFO_COUNT;
    if (task_info(mach_task_self(), MACH_TASK_BASIC_INFO, reinterpret_cast<task_info_t>(&info), &count) == KERN_SUCCESS) {
        ws = static_cast<double>(info.resident_size) / (1024.0 * 1024.0);
        commit = ws;
    }
#else
    FILE* fp = std::fopen("/proc/self/statm", "r");
    if (fp) {
        unsigned long size_pages = 0, rss_pages = 0;
        if (std::fscanf(fp, "%lu %lu", &size_pages, &rss_pages) == 2) {
            const double page = static_cast<double>(sysconf(_SC_PAGESIZE));
            ws = (static_cast<double>(rss_pages) * page) / (1024.0 * 1024.0);
            commit = ws;
        }
        std::fclose(fp);
    }
#endif
    if (out_ws_mb) *out_ws_mb = ws;
    if (out_commit_mb) *out_commit_mb = commit;
}

bool discard_pixels(const uint8_t*, uint32_t, uint32_t, uint32_t, void*) {
    return true;
}

double percentile_sorted(const double* sorted, uint32_t count, double p) noexcept {
    if (!sorted || count == 0u) return 0.0;
    const double idx = p * static_cast<double>(count - 1u);
    const uint32_t lo = static_cast<uint32_t>(idx);
    const uint32_t hi = (lo + 1u < count) ? (lo + 1u) : lo;
    const double frac = idx - static_cast<double>(lo);
    return sorted[lo] * (1.0 - frac) + sorted[hi] * frac;
}

struct BenchOptions {
    const char* scene = "all";
    const char* renderer = nullptr;
    const char* dump_dir = nullptr;
    uint32_t frames = 300u;
    uint32_t warmup = 15u;
    bool windowed = false;
    bool json = false;
    bool profile_startup = false;
};

struct SceneMetrics {
    const char* name = "";
    uint32_t frames = 0u;
    double startup_ms = 0.0;
    double cpu_ms_per_frame = 0.0;
    double build_p50_ms = 0.0;
    double build_p99_ms = 0.0;
    double wall_p50_ms = 0.0;
    double wall_p99_ms = 0.0;
    double layout_p50_us = 0.0;
    double text_shape_p50_us = 0.0;
    double prim_build_p50_us = 0.0;
    double gpu_submit_p50_us = 0.0;
    double idle_cpu_pct = 0.0;
    double sort_p50_ms = 0.0;
    double peak_ws_mb = 0.0;
    double peak_commit_mb = 0.0;
    double vram_mb = 0.0;
    uint32_t draw_calls = 0u;
    uint32_t prim_count = 0u;
    bool ok = true;
};

struct BenchHost {
    SDL_Window* window = nullptr;
    Context* ctx = nullptr;
    bool windowed = false;
    uint32_t width = 1000u;
    uint32_t height = 700u;

    bool init(const BenchOptions& opt, uint32_t w, uint32_t h, double* out_create_ms = nullptr) noexcept {
        windowed = opt.windowed;
        width = w;
        height = h;
        const double t0 = now_ms();
        if (windowed) {
            window = SDL_CreateWindow("Etch Bench", static_cast<int>(w), static_cast<int>(h),
                                      SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
            if (!window) return false;
        }
        ctx = create_context({
            .window = window,
            .headless = !windowed,
            .gpu_driver = opt.renderer,
        });
        if (!ctx) {
            if (window) { SDL_DestroyWindow(window); window = nullptr; }
            return false;
        }
        set_theme(Theme::dark(), ctx);
        if (out_create_ms) *out_create_ms = now_ms() - t0;
        return true;
    }

    bool render_frame(uint32_t w, uint32_t h) noexcept {
        if (windowed) {
            SDL_Event ev;
            while (SDL_PollEvent(&ev)) process_event(ctx, ev);
            return render_window(ctx, theme(ctx).bg_canvas, window) == WindowRenderResult::Submitted;
        }
        return render_headless_pixels(ctx, {
            .frame_width = w,
            .frame_height = h,
            .x = 0u,
            .y = 0u,
            .width = 1u,
            .height = 1u,
            .clear_color = theme(ctx).bg_canvas,
            .receive = discard_pixels,
            .user_data = nullptr,
        });
    }

    void maybe_dump(const BenchOptions& opt, const char* name, uint32_t w, uint32_t h) noexcept {
        if (!opt.dump_dir || windowed) return;
        char path[512];
        std::snprintf(path, sizeof(path), "%s/etch_%s.png", opt.dump_dir, name);
        (void)render_headless_png(ctx, w, h, path, theme(ctx).bg_canvas);
    }

    void begin(uint32_t w, uint32_t h) noexcept {
        if (windowed) {
            begin_window_frame(ctx, window, 1.0f / 60.0f);
        } else {
            begin_frame(ctx, {.viewport_w = w, .viewport_h = h, .dt_seconds = 1.0f / 60.0f});
        }
    }

    void end() noexcept {
        if (windowed) {
            end_window_frame(ctx);
        } else {
            end_frame(ctx);
        }
    }

    void shutdown() noexcept {
        if (ctx) { destroy_context(ctx); ctx = nullptr; }
        if (window) { SDL_DestroyWindow(window); window = nullptr; }
    }
};

struct FrameSamples {
    double* build_ms = nullptr;
    double* wall_ms = nullptr;
    double* layout_us = nullptr;
    double* text_shape_us = nullptr;
    double* prim_build_us = nullptr;
    double* gpu_submit_us = nullptr;
    uint32_t cap = 0u;
    uint32_t count = 0u;

    bool init(uint32_t n) noexcept {
        cap = n;
        count = 0u;
        build_ms = static_cast<double*>(std::calloc(n, sizeof(double)));
        wall_ms = static_cast<double*>(std::calloc(n, sizeof(double)));
        layout_us = static_cast<double*>(std::calloc(n, sizeof(double)));
        text_shape_us = static_cast<double*>(std::calloc(n, sizeof(double)));
        prim_build_us = static_cast<double*>(std::calloc(n, sizeof(double)));
        gpu_submit_us = static_cast<double*>(std::calloc(n, sizeof(double)));
        return build_ms && wall_ms && layout_us && text_shape_us && prim_build_us && gpu_submit_us;
    }

    void free_all() noexcept {
        std::free(build_ms);
        std::free(wall_ms);
        std::free(layout_us);
        std::free(text_shape_us);
        std::free(prim_build_us);
        std::free(gpu_submit_us);
        *this = {};
    }

    void push(double b_ms, double w_ms, const FrameTraceSample& tr) noexcept {
        if (count >= cap) return;
        build_ms[count] = b_ms;
        wall_ms[count] = w_ms;
        layout_us[count] = tr.layout_us;
        text_shape_us[count] = tr.text_shape_us;
        prim_build_us[count] = tr.prim_build_us;
        gpu_submit_us[count] = tr.gpu_submit_us;
        ++count;
    }

    void summarize(SceneMetrics* out) noexcept {
        if (count == 0u) return;
        std::sort(build_ms, build_ms + count);
        std::sort(wall_ms, wall_ms + count);
        std::sort(layout_us, layout_us + count);
        std::sort(text_shape_us, text_shape_us + count);
        std::sort(prim_build_us, prim_build_us + count);
        std::sort(gpu_submit_us, gpu_submit_us + count);
        out->build_p50_ms = percentile_sorted(build_ms, count, 0.50);
        out->build_p99_ms = percentile_sorted(build_ms, count, 0.99);
        out->wall_p50_ms = percentile_sorted(wall_ms, count, 0.50);
        out->wall_p99_ms = percentile_sorted(wall_ms, count, 0.99);
        out->layout_p50_us = percentile_sorted(layout_us, count, 0.50);
        out->text_shape_p50_us = percentile_sorted(text_shape_us, count, 0.50);
        out->prim_build_p50_us = percentile_sorted(prim_build_us, count, 0.50);
        out->gpu_submit_p50_us = percentile_sorted(gpu_submit_us, count, 0.50);
    }
};

void sample_trace_and_mem(Context* ctx, FrameTraceSample* out_tr, SceneMetrics* m) noexcept {
    FrameTraceSample tr = {};
    const uint32_t n = trace_sample_count(ctx);
    if (n > 0u && trace_get_sample(ctx, n - 1u, &tr)) {
        m->draw_calls = tr.ui_draw_calls;
        m->prim_count = tr.prim_count;
        const double vram = static_cast<double>(tr.estimated_vram_bytes) / (1024.0 * 1024.0);
        if (vram > m->vram_mb) m->vram_mb = vram;
    }
    double ws = 0.0, commit = 0.0;
    os_process_memory_mb(&ws, &commit);
    if (ws > m->peak_ws_mb) m->peak_ws_mb = ws;
    if (commit > m->peak_commit_mb) m->peak_commit_mb = commit;
    if (out_tr) *out_tr = tr;
}

// ============================================================================
// Scene 1: resting (mygo.run "Starting and resting" — 1 counter + 3 buttons)
// ============================================================================
void build_resting_ui(int32_t count) noexcept {
    const Theme& th = theme();
    begin_box({
        .id = id("resting-root"),
        .axis = Axis::Col,
        .width = Sizing::grow(),
        .height = Sizing::grow(),
        .padding = Padding::all(32.0f),
        .gap = 18.0f,
        .align_x = AlignX::Center,
        .align_y = AlignY::Center,
        .background = th.bg_canvas,
    });
    char num_buf[32];
    std::snprintf(num_buf, sizeof(num_buf), "%d", count);
    text(str_cstr(num_buf), {
        .color = th.text_primary,
        .font_size_px = 42.0f,
        .font_id = kFontBold,
        .wrap = false,
        .opentype_flags = OpenTypeFlag_TabularNums,
    });
    begin_box({
        .id = id("resting-buttons"),
        .axis = Axis::Row,
        .gap = 12.0f,
    });
    (void)button({.id = id("btn-dec"), .label = str_cstr("Decrement"), .width = Sizing::fixed(120.0f)});
    (void)button({.id = id("btn-inc"), .label = str_cstr("Increment"), .variant = ButtonVariant::Primary, .width = Sizing::fixed(120.0f)});
    (void)button({.id = id("btn-rst"), .label = str_cstr("Reset"), .variant = ButtonVariant::Ghost, .width = Sizing::fixed(100.0f)});
    end_box();
    end_box();
}

SceneMetrics run_resting(const BenchOptions& opt) noexcept {
    SceneMetrics m = {};
    m.name = "resting";
    m.frames = 1u;

    BenchHost host = {};
    const double t0 = now_ms();
    if (!host.init(opt, 800u, 600u)) { m.ok = false; return m; }
    set_trace_enabled(host.ctx, true);

    host.begin(800u, 600u);
    build_resting_ui(0);
    host.end();
    m.ok &= host.render_frame(800u, 600u);
    m.startup_ms = now_ms() - t0;
    host.maybe_dump(opt, "resting", 800u, 600u);

    FrameTraceSample tr = {};
    sample_trace_and_mem(host.ctx, &tr, &m);
    m.layout_p50_us = tr.layout_us;
    m.text_shape_p50_us = tr.text_shape_us;
    m.prim_build_p50_us = tr.prim_build_us;
    m.gpu_submit_p50_us = tr.gpu_submit_us;

    // Measure 1500 ms resting idle CPU with zero new frames submitted.
    const double idle_t0 = now_ms();
    const double cpu0 = os_process_cpu_ms();
    while ((now_ms() - idle_t0) < 1500.0) {
        if (host.windowed) {
            SDL_Event ev;
            if (SDL_WaitEventTimeout(&ev, 50)) {
                process_event(host.ctx, ev);
            }
        } else {
            SDL_Delay(50);
        }
    }
    const double idle_dt = now_ms() - idle_t0;
    const double cpu_dt = os_process_cpu_ms() - cpu0;
    m.idle_cpu_pct = (idle_dt > 0.0) ? ((cpu_dt / idle_dt) * 100.0) : 0.0;
    sample_trace_and_mem(host.ctx, nullptr, &m);

    host.shutdown();
    return m;
}

// ============================================================================
// Scene 2: list_100k (mygo.run "Scrolling a long list" — 100K virtualized rows,
// 3 texts per row, scrolling 8 DIPs every frame)
// ============================================================================
static constexpr const char* kLogLevels[4] = {"INFO ", "WARN ", "DEBUG", "ERROR"};
static constexpr const char* kLogTopics[8] = {
    "scheduler: flushed render batch with zero heap allocations",
    "gpu.pipeline: reused persistent ring slice for quad instances",
    "text.harfbuzz: shaped cluster run hit glyph atlas cache",
    "layout.flex: resolved constraint pass across container tree",
    "io.watcher: stat poll clean across workspace roots",
    "net.tls: keepalive session reused without renegotiation",
    "store.avl: balanced chunk tree after incremental splice",
    "a11y.tree: updated semantic bounds for visible region",
};

SceneMetrics run_list_100k(const BenchOptions& opt) noexcept {
    SceneMetrics m = {};
    m.name = "list_100k";
    m.frames = opt.frames;

    BenchHost host = {};
    if (!host.init(opt, 1000u, 700u)) { m.ok = false; return m; }
    FrameSamples samples = {};
    if (!samples.init(opt.frames)) { host.shutdown(); m.ok = false; return m; }

    constexpr uint32_t kRows = 100000u;
    const uint32_t list_id = id("bench-log-list");
    const Theme& th = theme(host.ctx);
    const Color level_colors[4] = {th.accent, th.warning, th.text_muted, th.danger};

    double scroll_y = 0.0;
    double cpu_start = 0.0;
    const uint32_t total = opt.warmup + opt.frames;
    for (uint32_t f = 0u; f < total; ++f) {
        if (f == opt.warmup) {
            trace_clear(host.ctx);
            set_trace_enabled(host.ctx, true);
            cpu_start = os_process_cpu_ms();
        }
        const double frame_t0 = now_ms();
        host.begin(1000u, 700u);
        set_virtual_list_scroll_offset(list_id, scroll_y, true);
        begin_box({
            .id = id("list-100k-root"),
            .axis = Axis::Col,
            .width = Sizing::grow(),
            .height = Sizing::grow(),
            .padding = Padding::all(12.0f),
            .background = th.bg_canvas,
        });
        const VirtualListSlice sl = begin_virtual_list({
            .id = list_id,
            .item_count = kRows,
            .item_height_px = 26.0f,
            .overscan_rows = 2u,
            .width = Sizing::grow(),
            .height = Sizing::grow(),
            .background = th.bg_surface,
            .border_color = th.border_subtle,
            .border_width = 1.0f,
            .radius = Corners::all(6.0f),
        });
        for (uint32_t i = sl.first_index; i < sl.end_index; ++i) {
            const uint32_t lvl = i & 3u;
            char ts[32];
            char msg[128];
            const uint32_t sec = i % 60u;
            const uint32_t min = (i / 60u) % 60u;
            const uint32_t hr = (i / 3600u) % 24u;
            std::snprintf(ts, sizeof(ts), "%02u:%02u:%02u.%03u", hr, min, sec, i % 1000u);
            std::snprintf(msg, sizeof(msg), "#%06u %s", i, kLogTopics[i & 7u]);

            begin_box({
                .id = id_index(id("log-row"), i),
                .axis = Axis::Row,
                .width = Sizing::grow(),
                .height = Sizing::fixed(26.0f),
                .padding = Padding::xy(10.0f, 4.0f),
                .gap = 12.0f,
                .align_y = AlignY::Center,
                .background = (i & 1u) ? Color::rgba(1.0f, 1.0f, 1.0f, 0.03f) : Color::transparent(),
            });
            text(str_cstr(ts), {.color = th.text_muted, .font_size_px = 12.0f, .font_id = kFontMono, .wrap = false});
            text(str_cstr(kLogLevels[lvl]), {.color = level_colors[lvl], .font_size_px = 12.0f, .font_id = kFontBold, .wrap = false});
            text(str_cstr(msg), {.color = th.text_primary, .font_size_px = 12.5f, .font_id = kFontSans, .wrap = false, .ellipsis = true});
            end_box();
        }
        end_virtual_list();
        end_box();
        host.end();
        const double build_ms = now_ms() - frame_t0;
        m.ok &= host.render_frame(1000u, 700u);
        const double wall_ms = now_ms() - frame_t0;

        if (f >= opt.warmup) {
            FrameTraceSample tr = {};
            sample_trace_and_mem(host.ctx, &tr, &m);
            samples.push(build_ms, wall_ms, tr);
        }
        scroll_y += 8.0;
    }
    const double cpu_total = os_process_cpu_ms() - cpu_start;
    m.cpu_ms_per_frame = cpu_total / static_cast<double>(opt.frames);
    host.maybe_dump(opt, "list_100k", 1000u, 700u);
    samples.summarize(&m);
    samples.free_all();
    host.shutdown();
    return m;
}

// ============================================================================
// Scene 3: list_1m (gui-bench "List 1M" — 1,000,000 virtualized order rows + sort)
// ============================================================================
struct OrderRow {
    uint32_t id;
    uint32_t amount_cents;
    uint16_t customer_idx;
    uint8_t status;
};

int cmp_order_asc(const void* a, const void* b) {
    const auto* oa = static_cast<const OrderRow*>(a);
    const auto* ob = static_cast<const OrderRow*>(b);
    if (oa->amount_cents < ob->amount_cents) return -1;
    if (oa->amount_cents > ob->amount_cents) return 1;
    return (oa->id < ob->id) ? -1 : (oa->id > ob->id ? 1 : 0);
}

int cmp_order_desc(const void* a, const void* b) {
    return -cmp_order_asc(a, b);
}

SceneMetrics run_list_1m(const BenchOptions& opt) noexcept {
    SceneMetrics m = {};
    m.name = "list_1m";
    m.frames = opt.frames;

    constexpr uint32_t kRows = 1000000u;
    auto* rows = static_cast<OrderRow*>(std::malloc(sizeof(OrderRow) * kRows));
    if (!rows) { m.ok = false; return m; }
    uint32_t rng = 0x12345678u;
    for (uint32_t i = 0u; i < kRows; ++i) {
        rng = rng * 1664525u + 1013904223u;
        rows[i].id = i + 1u;
        rows[i].amount_cents = 500u + (rng % 950000u);
        rows[i].customer_idx = static_cast<uint16_t>((rng >> 16) & 15u);
        rows[i].status = static_cast<uint8_t>((rng >> 24) & 3u);
    }

    static constexpr const char* kCustomers[16] = {
        "Northwind Labs", "Helios Audio", "Kestrel Systems", "Aperture Foundry",
        "Meridian Cloud", "Stratos Robotics", "Boreal Analytics", "Cobalt Works",
        "Vespera Media", "Solstice Bio", "Obsidian Micro", "Aurelia Design",
        "Cascadia Data", "Lumen Precision", "Cinder Storage", "Polaris Instruments",
    };
    static constexpr const char* kStatus[4] = {"Paid", "Pending", "Shipped", "Refunded"};

    BenchHost host = {};
    const double start_t0 = now_ms();
    if (!host.init(opt, 1280u, 800u)) { std::free(rows); m.ok = false; return m; }
    FrameSamples samples = {};
    if (!samples.init(opt.frames)) { host.shutdown(); std::free(rows); m.ok = false; return m; }

    const uint32_t list_id = id("bench-1m-list");
    const Theme& th = theme(host.ctx);

    auto draw_once = [&](double scroll_y) noexcept {
        host.begin(1280u, 800u);
        set_virtual_list_scroll_offset(list_id, scroll_y, true);
        begin_box({
            .id = id("list-1m-root"),
            .axis = Axis::Col,
            .width = Sizing::grow(),
            .height = Sizing::grow(),
            .padding = Padding::all(12.0f),
            .background = th.bg_canvas,
        });
        const VirtualListSlice sl = begin_virtual_list({
            .id = list_id,
            .item_count = kRows,
            .item_height_px = 28.0f,
            .overscan_rows = 2u,
            .width = Sizing::grow(),
            .height = Sizing::grow(),
            .background = th.bg_surface,
            .border_color = th.border_subtle,
            .border_width = 1.0f,
            .radius = Corners::all(6.0f),
        });
        for (uint32_t i = sl.first_index; i < sl.end_index; ++i) {
            const OrderRow& r = rows[i];
            char id_buf[24];
            char amt_buf[24];
            std::snprintf(id_buf, sizeof(id_buf), "ORD-%07u", r.id);
            std::snprintf(amt_buf, sizeof(amt_buf), "$%u.%02u", r.amount_cents / 100u, r.amount_cents % 100u);
            begin_box({
                .id = id_index(id("ord-row"), i),
                .axis = Axis::Row,
                .width = Sizing::grow(),
                .height = Sizing::fixed(28.0f),
                .padding = Padding::xy(12.0f, 4.0f),
                .gap = 20.0f,
                .align_y = AlignY::Center,
                .background = (i & 1u) ? Color::rgba(1.0f, 1.0f, 1.0f, 0.03f) : Color::transparent(),
            });
            text(str_cstr(id_buf), {.color = th.text_muted, .font_size_px = 12.0f, .font_id = kFontMono, .wrap = false});
            text(str_cstr(kCustomers[r.customer_idx]), {.color = th.text_primary, .font_size_px = 12.5f, .wrap = false});
            text(str_cstr(amt_buf), {.color = th.accent, .font_size_px = 12.5f, .font_id = kFontMono, .wrap = false, .opentype_flags = OpenTypeFlag_TabularNums});
            text(str_cstr(kStatus[r.status]), {.color = th.text_secondary, .font_size_px = 12.0f, .wrap = false});
            end_box();
        }
        end_virtual_list();
        end_box();
        host.end();
    };

    // First present startup latency.
    draw_once(0.0);
    m.ok &= host.render_frame(1280u, 800u);
    m.startup_ms = now_ms() - start_t0;

    // Scrolling 300 frames at 12 DIPs/frame.
    double scroll_y = 0.0;
    double cpu_start = 0.0;
    const uint32_t total = opt.warmup + opt.frames;
    for (uint32_t f = 0u; f < total; ++f) {
        if (f == opt.warmup) {
            trace_clear(host.ctx);
            set_trace_enabled(host.ctx, true);
            cpu_start = os_process_cpu_ms();
        }
        const double t0 = now_ms();
        draw_once(scroll_y);
        const double b_ms = now_ms() - t0;
        m.ok &= host.render_frame(1280u, 800u);
        const double w_ms = now_ms() - t0;
        if (f >= opt.warmup) {
            FrameTraceSample tr = {};
            sample_trace_and_mem(host.ctx, &tr, &m);
            samples.push(b_ms, w_ms, tr);
        }
        scroll_y += 12.0;
    }
    m.cpu_ms_per_frame = (os_process_cpu_ms() - cpu_start) / static_cast<double>(opt.frames);
    samples.summarize(&m);

    // Measure 5 real 1,000,000-row sort + frame present operations (median).
    double sort_times[5] = {};
    for (uint32_t s = 0u; s < 5u; ++s) {
        const double st0 = now_ms();
        std::qsort(rows, kRows, sizeof(OrderRow), (s & 1u) ? cmp_order_desc : cmp_order_asc);
        draw_once(0.0);
        m.ok &= host.render_frame(1280u, 800u);
        sort_times[s] = now_ms() - st0;
    }
    std::sort(sort_times, sort_times + 5);
    m.sort_p50_ms = sort_times[2];
    sample_trace_and_mem(host.ctx, nullptr, &m);

    samples.free_all();
    host.shutdown();
    std::free(rows);
    return m;
}

// ============================================================================
// Scene 4: dashboard_600 (mygo.run "A live dashboard" — 600 cells, each with
// its own background and a number that changes every single frame)
// ============================================================================
SceneMetrics run_dashboard_600(const BenchOptions& opt) noexcept {
    SceneMetrics m = {};
    m.name = "dashboard_600";
    m.frames = opt.frames;

    BenchHost host = {};
    if (!host.init(opt, 1280u, 800u)) { m.ok = false; return m; }
    FrameSamples samples = {};
    if (!samples.init(opt.frames)) { host.shutdown(); m.ok = false; return m; }

    constexpr uint32_t kCols = 20u;
    constexpr uint32_t kRows = 30u;
    constexpr uint32_t kCells = kCols * kRows;
    const Theme& th = theme(host.ctx);

    double cpu_start = 0.0;
    const uint32_t total = opt.warmup + opt.frames;
    for (uint32_t f = 0u; f < total; ++f) {
        if (f == opt.warmup) {
            trace_clear(host.ctx);
            set_trace_enabled(host.ctx, true);
            cpu_start = os_process_cpu_ms();
        }
        const double t0 = now_ms();
        host.begin(1280u, 800u);
        begin_box({
            .id = id("dash-600-root"),
            .axis = Axis::Col,
            .width = Sizing::grow(),
            .height = Sizing::grow(),
            .padding = Padding::all(8.0f),
            .gap = 3.0f,
            .background = th.bg_canvas,
            .row_gap = 3.0f,
            .grid_columns = static_cast<uint16_t>(kCols),
        });
        for (uint32_t c = 0u; c < kCells; ++c) {
            const uint32_t v = (c * 37u + f * 13u) % 10000u;
            const float heat = static_cast<float>(v) / 10000.0f;
            const Color bg = (v >= 5000u)
                ? Color::rgba(0.10f, 0.18f + heat * 0.22f, 0.22f, 1.0f)
                : Color::rgba(0.18f + heat * 0.22f, 0.12f, 0.18f, 1.0f);
            char num[16];
            std::snprintf(num, sizeof(num), "%04u", v);
            begin_box({
                .id = id_index(id("cell"), c),
                .axis = Axis::Row,
                .width = Sizing::grow(),
                .height = Sizing::fixed(22.0f),
                .align_x = AlignX::Center,
                .align_y = AlignY::Center,
                .background = bg,
                .radius = Corners::all(3.0f),
            });
            text(str_cstr(num), {
                .color = th.text_primary,
                .font_size_px = 11.5f,
                .font_id = kFontMono,
                .wrap = false,
                .opentype_flags = OpenTypeFlag_TabularNums,
            });
            end_box();
        }
        end_box();
        host.end();
        const double b_ms = now_ms() - t0;
        m.ok &= host.render_frame(1280u, 800u);
        const double w_ms = now_ms() - t0;
        if (f >= opt.warmup) {
            FrameTraceSample tr = {};
            sample_trace_and_mem(host.ctx, &tr, &m);
            samples.push(b_ms, w_ms, tr);
        }
    }
    m.cpu_ms_per_frame = (os_process_cpu_ms() - cpu_start) / static_cast<double>(opt.frames);
    host.maybe_dump(opt, "dashboard_600", 1280u, 800u);
    samples.summarize(&m);
    samples.free_all();
    host.shutdown();
    return m;
}

// ============================================================================
// Scene 5: doc_resize_20k (mygo.run "Resizing a document" — 40 paragraphs,
// ~20,000 chars, wrapped again to a width that changes every frame)
// ============================================================================
static constexpr const char* kParagraphSeeds[5] = {
    "Modern GPU user interfaces balance subpixel text sharpness with predictable frame budgets. When a user drags a window border smoothly across a high-refresh display, every paragraph in view must re-break line clusters without stalling the main thread or thrashing the glyph atlas cache. Deterministic arena allocators eliminate per-frame heap churn so tail latencies remain flat even under sustained resize sweeps across wide and narrow viewports. ",
    "Immediate-mode ergonomics paired with retained layout caching let application authors write straightforward C++ or TSX trees without hand-tuning invalidation graphs. By separating shaping, line breaking, and instance submission into compact POD structures, the engine streams thousands of text runs into a handful of coalesced draw calls while keeping resident memory tight and shader register pressure minimal across D3D12, Vulkan, and Metal. ",
    "Typography readability depends on consistent baseline alignment, optical weight selection, and polarity-aware stem darkening on standard-DPI panels. Continuous quadratic Bezier evaluation handles zoomed headings and vector icons cleanly without snapping glyph strokes during spring animations, whereas hinted single-channel coverage atlases keep dense prose paragraphs crisp at body sizes from eleven to sixteen logical pixels. ",
    "Accessibility trees, IME composition windows, bidirectional cursor navigation, and cross-block text selection must share the exact same geometry produced during the layout pass. Maintaining a single source of truth prevents drift between painted glyphs, pointer hitboxes, and platform screen readers, ensuring that resizing a document never breaks caret placement or selection rectangles for either left-to-right or right-to-left scripts. ",
    "Production desktop workbenches combine long-form technical documentation, multi-cursor code editors, terminal emulators, and sandboxed interactive cards inside one unified window. Measuring cold startup, resting power draw, virtualized list scrolling, high-frequency telemetry grids, and continuous prose reflow gives an honest picture of real-world responsiveness rather than synthetic micro-benchmarks that ignore GPU submission and memory residency. ",
};

SceneMetrics run_doc_resize_20k(const BenchOptions& opt) noexcept {
    SceneMetrics m = {};
    m.name = "doc_resize_20k";
    m.frames = opt.frames;

    constexpr uint32_t kParagraphs = 40u;
    // Each paragraph ~500 bytes -> 40 * ~500 = ~20,000 characters total.
    char paragraphs[kParagraphs][560] = {};
    for (uint32_t i = 0u; i < kParagraphs; ++i) {
        std::snprintf(paragraphs[i], sizeof(paragraphs[i]), "[%02u] %s", i + 1u, kParagraphSeeds[i % 5u]);
    }

    BenchHost host = {};
    if (!host.init(opt, 1000u, 800u)) { m.ok = false; return m; }
    FrameSamples samples = {};
    if (!samples.init(opt.frames)) { host.shutdown(); m.ok = false; return m; }

    const Theme& th = theme(host.ctx);
    double cpu_start = 0.0;
    const uint32_t total = opt.warmup + opt.frames;
    for (uint32_t f = 0u; f < total; ++f) {
        if (f == opt.warmup) {
            trace_clear(host.ctx);
            set_trace_enabled(host.ctx, true);
            cpu_start = os_process_cpu_ms();
        }
        // Oscillate document column width every single frame between 420px and 920px.
        const float phase = static_cast<float>(f % 100u) / 100.0f;
        const float tri = (phase < 0.5f) ? (phase * 2.0f) : ((1.0f - phase) * 2.0f);
        const float col_w = 420.0f + tri * 500.0f;

        const double t0 = now_ms();
        host.begin(1000u, 800u);
        begin_box({
            .id = id("doc-resize-root"),
            .axis = Axis::Col,
            .width = Sizing::grow(),
            .height = Sizing::grow(),
            .padding = Padding::all(16.0f),
            .background = th.bg_canvas,
            .clip_children = true,
            .scroll_y = true,
        });
        begin_box({
            .id = id("doc-resize-col"),
            .axis = Axis::Col,
            .width = Sizing::fixed(col_w),
            .height = Sizing::fit(),
            .gap = 12.0f,
        });
        for (uint32_t i = 0u; i < kParagraphs; ++i) {
            text(str_cstr(paragraphs[i]), {
                .color = th.text_primary,
                .font_size_px = 14.0f,
                .font_id = kFontSans,
                .wrap = true,
                .id = id_index(id("para"), i),
            });
        }
        end_box();
        end_box();
        host.end();
        const double b_ms = now_ms() - t0;
        m.ok &= host.render_frame(1000u, 800u);
        const double w_ms = now_ms() - t0;
        if (f >= opt.warmup) {
            FrameTraceSample tr = {};
            sample_trace_and_mem(host.ctx, &tr, &m);
            samples.push(b_ms, w_ms, tr);
        }
    }
    m.cpu_ms_per_frame = (os_process_cpu_ms() - cpu_start) / static_cast<double>(opt.frames);
    host.maybe_dump(opt, "doc_resize_20k", 1000u, 800u);
    samples.summarize(&m);
    samples.free_all();
    host.shutdown();
    return m;
}

// ============================================================================
// Scene 6: app_1000 (gui-bench "App 1,000 rows" — HONEST non-virtualized 1,000
// rows inside a scroll container, ~6,000+ real elements, mutating 1 label/frame)
// ============================================================================
SceneMetrics run_app_1000(const BenchOptions& opt) noexcept {
    SceneMetrics m = {};
    m.name = "app_1000_nonvirtual";
    const uint32_t run_frames = (opt.frames > 120u) ? 120u : opt.frames;
    m.frames = run_frames;

    BenchHost host = {};
    if (!host.init(opt, 1280u, 800u)) { m.ok = false; return m; }
    FrameSamples samples = {};
    if (!samples.init(run_frames)) { host.shutdown(); m.ok = false; return m; }

    constexpr uint32_t kRows = 1000u;
    const Theme& th = theme(host.ctx);
    const uint32_t scroll_id = id("app-orders-scroll");

    static constexpr const char* kCustomers[8] = {
        "Northwind", "Helios", "Kestrel", "Aperture", "Meridian", "Stratos", "Boreal", "Cobalt"
    };
    static constexpr const char* kStatus[4] = {"Paid", "Pending", "Shipped", "Refunded"};

    double cpu_start = 0.0;
    const uint32_t total = opt.warmup + run_frames;
    for (uint32_t f = 0u; f < total; ++f) {
        if (f == opt.warmup) {
            trace_clear(host.ctx);
            set_trace_enabled(host.ctx, true);
            cpu_start = os_process_cpu_ms();
        }
        const double t0 = now_ms();
        host.begin(1280u, 800u);
        set_scroll_offset(scroll_id, {0.0f, static_cast<float>((f % 60u) * 8u)}, true);

        begin_box({
            .id = id("app-root"),
            .axis = Axis::Row,
            .width = Sizing::grow(),
            .height = Sizing::grow(),
            .background = th.bg_canvas,
        });
        // Sidebar
        begin_box({
            .id = id("app-sidebar"),
            .axis = Axis::Col,
            .width = Sizing::fixed(200.0f),
            .height = Sizing::grow(),
            .padding = Padding::all(12.0f),
            .gap = 6.0f,
            .background = th.bg_surface,
            .border_color = th.border_subtle,
            .border_width = 1.0f,
        });
        text(str_cstr("Analytics"), {.color = th.text_primary, .font_size_px = 15.0f, .font_id = kFontBold, .wrap = false});
        char live_tick[32];
        std::snprintf(live_tick, sizeof(live_tick), "Tick #%u", f);
        text(str_cstr(live_tick), {.color = th.accent, .font_size_px = 12.0f, .font_id = kFontMono, .wrap = false});
        end_box();

        // Main panel with 1,000 real non-virtualized rows
        begin_box({
            .id = id("app-main"),
            .axis = Axis::Col,
            .width = Sizing::grow(),
            .height = Sizing::grow(),
            .padding = Padding::all(12.0f),
            .gap = 10.0f,
        });
        begin_box({
            .id = id("app-cards"),
            .axis = Axis::Row,
            .width = Sizing::grow(),
            .height = Sizing::fixed(64.0f),
            .gap = 10.0f,
        });
        for (uint32_t k = 0u; k < 4u; ++k) {
            begin_box({
                .id = id_index(id("mcard"), k),
                .axis = Axis::Col,
                .width = Sizing::grow(),
                .height = Sizing::grow(),
                .padding = Padding::all(10.0f),
                .background = th.bg_surface,
                .border_color = th.border_subtle,
                .border_width = 1.0f,
                .radius = Corners::all(6.0f),
            });
            char val[24];
            std::snprintf(val, sizeof(val), "$%u,420", 12u + k * 7u + (k == 0u ? (f % 9u) : 0u));
            text(str_cstr(val), {.color = th.text_primary, .font_size_px = 18.0f, .font_id = kFontBold, .wrap = false});
            end_box();
        }
        end_box();

        begin_box({
            .id = scroll_id,
            .axis = Axis::Col,
            .width = Sizing::grow(),
            .height = Sizing::grow(),
            .background = th.bg_surface,
            .border_color = th.border_subtle,
            .border_width = 1.0f,
            .radius = Corners::all(6.0f),
            .clip_children = true,
            .scroll_y = true,
        });
        for (uint32_t i = 0u; i < kRows; ++i) {
            char oid[20];
            char amt[20];
            std::snprintf(oid, sizeof(oid), "ORD-%04u", i + 1u);
            std::snprintf(amt, sizeof(amt), "$%u.%02u", 10u + (i * 19u) % 900u, (i * 7u) % 100u);
            begin_box({
                .id = id_index(id("nv-row"), i),
                .axis = Axis::Row,
                .width = Sizing::grow(),
                .height = Sizing::fixed(26.0f),
                .padding = Padding::xy(10.0f, 3.0f),
                .gap = 18.0f,
                .align_y = AlignY::Center,
                .background = (i & 1u) ? Color::rgba(1.0f, 1.0f, 1.0f, 0.025f) : Color::transparent(),
            });
            text(str_cstr(oid), {.color = th.text_muted, .font_size_px = 12.0f, .font_id = kFontMono, .wrap = false});
            text(str_cstr(kCustomers[i & 7u]), {.color = th.text_primary, .font_size_px = 12.0f, .wrap = false});
            text(str_cstr(amt), {.color = th.accent, .font_size_px = 12.0f, .font_id = kFontMono, .wrap = false});
            text(str_cstr(kStatus[i & 3u]), {.color = th.text_secondary, .font_size_px = 12.0f, .wrap = false});
            end_box();
        }
        end_box();
        end_box();
        end_box();
        host.end();

        const double b_ms = now_ms() - t0;
        m.ok &= host.render_frame(1280u, 800u);
        const double w_ms = now_ms() - t0;
        if (f >= opt.warmup) {
            FrameTraceSample tr = {};
            sample_trace_and_mem(host.ctx, &tr, &m);
            samples.push(b_ms, w_ms, tr);
        }
    }
    m.cpu_ms_per_frame = (os_process_cpu_ms() - cpu_start) / static_cast<double>(run_frames);
    host.maybe_dump(opt, "app_1000", 1280u, 800u);
    samples.summarize(&m);
    samples.free_all();
    host.shutdown();
    return m;
}

void print_table(const SceneMetrics* list, uint32_t count, const BenchOptions& opt) noexcept {
    std::printf("\nEtch " ETCH_VERSION_STRING " Benchmark (%s, renderer=%s)\n",
                opt.windowed ? "windowed" : "headless-gpu",
                opt.renderer ? opt.renderer : "default");
    std::printf("%-20s %8s %8s %8s %8s %8s %8s %6s %7s %7s %8s\n",
                "Scene", "CPU/f", "Build50", "Wall50", "Wall99", "Lay(us)", "Shp(us)",
                "DC", "WS(MB)", "VR(MB)", "Extra");
    std::printf("------------------------------------------------------------------------------------------------------------\n");
    for (uint32_t i = 0u; i < count; ++i) {
        const SceneMetrics& m = list[i];
        char extra[48] = "-";
        if (std::strcmp(m.name, "resting") == 0) {
            std::snprintf(extra, sizeof(extra), "start=%.1fms idle=%.2f%%", m.startup_ms, m.idle_cpu_pct);
        } else if (std::strcmp(m.name, "list_1m") == 0) {
            std::snprintf(extra, sizeof(extra), "sort1M=%.1fms", m.sort_p50_ms);
        }
        std::printf("%-20s %7.2fms %7.2fms %7.2fms %7.2fms %8.0f %8.0f %6u %7.1f %7.1f %s\n",
                    m.name, m.cpu_ms_per_frame, m.build_p50_ms, m.wall_p50_ms, m.wall_p99_ms,
                    m.layout_p50_us, m.text_shape_p50_us, m.draw_calls, m.peak_ws_mb, m.vram_mb, extra);
    }
}

void print_json(const SceneMetrics* list, uint32_t count, const BenchOptions& opt) noexcept {
    std::printf("{\"framework\":\"etch\",\"version\":\"" ETCH_VERSION_STRING "\",\"mode\":\"%s\",\"renderer\":\"%s\",\"scenes\":[",
                opt.windowed ? "windowed" : "headless-gpu",
                opt.renderer ? opt.renderer : "default");
    for (uint32_t i = 0u; i < count; ++i) {
        const SceneMetrics& m = list[i];
        if (i > 0u) std::printf(",");
        std::printf("{\"name\":\"%s\",\"ok\":%s,\"frames\":%u,\"startup_ms\":%.3f,\"cpu_ms_per_frame\":%.3f,"
                    "\"build_p50_ms\":%.3f,\"build_p99_ms\":%.3f,\"wall_p50_ms\":%.3f,\"wall_p99_ms\":%.3f,"
                    "\"layout_p50_us\":%.1f,\"text_shape_p50_us\":%.1f,\"prim_build_p50_us\":%.1f,"
                    "\"gpu_submit_p50_us\":%.1f,\"idle_cpu_pct\":%.3f,\"sort_p50_ms\":%.3f,"
                    "\"draw_calls\":%u,\"prim_count\":%u,\"peak_ws_mb\":%.2f,\"peak_commit_mb\":%.2f,\"vram_mb\":%.2f}",
                    m.name, m.ok ? "true" : "false", m.frames, m.startup_ms, m.cpu_ms_per_frame,
                    m.build_p50_ms, m.build_p99_ms, m.wall_p50_ms, m.wall_p99_ms,
                    m.layout_p50_us, m.text_shape_p50_us, m.prim_build_p50_us,
                    m.gpu_submit_p50_us, m.idle_cpu_pct, m.sort_p50_ms,
                    m.draw_calls, m.prim_count, m.peak_ws_mb, m.peak_commit_mb, m.vram_mb);
    }
    std::printf("]}\n");
}

} // namespace

int main(int argc, char** argv) {
    BenchOptions opt = {};
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--scene") == 0 && (i + 1) < argc) {
            opt.scene = argv[++i];
        } else if (std::strcmp(argv[i], "--renderer") == 0 && (i + 1) < argc) {
            opt.renderer = argv[++i];
            if (std::strcmp(opt.renderer, "d3d12") == 0) opt.renderer = "direct3d12";
        } else if (std::strcmp(argv[i], "--frames") == 0 && (i + 1) < argc) {
            const int v = std::atoi(argv[++i]);
            if (v > 0) opt.frames = static_cast<uint32_t>(v);
        } else if (std::strcmp(argv[i], "--warmup") == 0 && (i + 1) < argc) {
            const int v = std::atoi(argv[++i]);
            if (v >= 0) opt.warmup = static_cast<uint32_t>(v);
        } else if (std::strcmp(argv[i], "--dump-dir") == 0 && (i + 1) < argc) {
            opt.dump_dir = argv[++i];
        } else if (std::strcmp(argv[i], "--windowed") == 0) {
            opt.windowed = true;
        } else if (std::strcmp(argv[i], "--json") == 0) {
            opt.json = true;
        } else if (std::strcmp(argv[i], "--profile-startup") == 0) {
            opt.profile_startup = true;
        }
    }

    auto log_step = [&](const char* label, double t_start, double* prev_t) noexcept {
        if (!opt.profile_startup) return;
        const double now = now_ms();
        double ws = 0.0, commit = 0.0;
        os_process_memory_mb(&ws, &commit);
        std::printf("[startup] %-24s +%6.1fms (total %6.1fms) | WS=%5.1fMB Commit=%5.1fMB\n",
                    label, now - *prev_t, now - t_start, ws, commit);
        *prev_t = now;
    };
    const double proc_t0 = now_ms();
    double prev_t = proc_t0;
    log_step("process_entry", proc_t0, &prev_t);

    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS)) {
        std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }
    log_step("SDL_Init(VIDEO|EVENTS)", proc_t0, &prev_t);

    if (opt.profile_startup) {
        Context* ctx = create_context({.window = nullptr, .headless = true, .gpu_driver = opt.renderer});
        log_step("create_context(headless)", proc_t0, &prev_t);
        if (ctx) {
            (void)gpu_device(ctx);
            log_step("gpu_device(init)", proc_t0, &prev_t);
            set_theme(Theme::dark(), ctx);
            begin_frame(ctx, {.viewport_w = 800u, .viewport_h = 600u, .dt_seconds = 1.0f / 60.0f});
            build_resting_ui(0);
            end_frame(ctx);
            log_step("frame0_cpu_build", proc_t0, &prev_t);
            (void)render_headless_pixels(ctx, {
                .frame_width = 800u, .frame_height = 600u, .x = 0u, .y = 0u, .width = 1u, .height = 1u,
                .clear_color = theme(ctx).bg_canvas, .receive = discard_pixels, .user_data = nullptr,
            });
            log_step("frame0_gpu_render", proc_t0, &prev_t);
            begin_frame(ctx, {.viewport_w = 800u, .viewport_h = 600u, .dt_seconds = 1.0f / 60.0f});
            build_resting_ui(1);
            end_frame(ctx);
            (void)render_headless_pixels(ctx, {
                .frame_width = 800u, .frame_height = 600u, .x = 0u, .y = 0u, .width = 1u, .height = 1u,
                .clear_color = theme(ctx).bg_canvas, .receive = discard_pixels, .user_data = nullptr,
            });
            log_step("frame1_warm", proc_t0, &prev_t);
            destroy_context(ctx);
            log_step("destroy_context", proc_t0, &prev_t);
        }
        SDL_Quit();
        return 0;
    }

    SceneMetrics results[6] = {};
    uint32_t count = 0u;
    const auto want = [&](const char* name) noexcept -> bool {
        return std::strcmp(opt.scene, "all") == 0 || std::strcmp(opt.scene, name) == 0;
    };

    if (want("resting")) results[count++] = run_resting(opt);
    if (want("list_100k")) results[count++] = run_list_100k(opt);
    if (want("list_1m")) results[count++] = run_list_1m(opt);
    if (want("dashboard_600")) results[count++] = run_dashboard_600(opt);
    if (want("doc_resize_20k")) results[count++] = run_doc_resize_20k(opt);
    if (want("app_1000")) results[count++] = run_app_1000(opt);

    bool all_ok = (count > 0u);
    for (uint32_t i = 0u; i < count; ++i) all_ok &= results[i].ok;

    if (opt.json) {
        print_json(results, count, opt);
    } else {
        print_table(results, count, opt);
    }

    SDL_Quit();
    return all_ok ? 0 : 1;
}
