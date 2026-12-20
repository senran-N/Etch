/* An out-of-tree consumer: public C99 SDK headers only. The browser verifier
   independently checks the *presented* result, not just this function's return. */
#include <etch/etch_c.h>
#include <SDL3/SDL.h>
#include <emscripten.h>
EM_JS(void, report_submitted, (void), { globalThis.etchFrameSubmitted = true; });

int main(void) {
    if (!SDL_Init(SDL_INIT_VIDEO)) return 1;
    SDL_Window* window = SDL_CreateWindow("Etch frame", 200, 120, SDL_WINDOW_RESIZABLE);
    if (!window) return 2;
    EtchContextDesc config = etch_context_desc_default();
    config.font_path = "/app.ttf";
    config.window = window;
    config.gpu_driver = "webgpu";
    EtchContext* ctx = etch_create_context(&config);
    if (!ctx) return 3;
    etch_set_current_context(ctx);
    EtchWindowFrameDesc frame = etch_window_frame_desc_default();
    frame.dt = 1.0f / 60.0f;
    etch_begin_window_frame(ctx, window, &frame);
    EtchBoxDesc root = etch_box_desc_default();
    root.width = etch_sizing_fixed(200);
    root.height = etch_sizing_fixed(120);
    etch_begin_box(&root);
    EtchBoxDesc tile = etch_box_desc_default();
    tile.width = etch_sizing_fixed(48);
    tile.height = etch_sizing_fixed(24);
    tile.background = etch_rgba8(196, 39, 59, 255);
    etch_box(&tile);
    etch_end_box();
    etch_end_window_frame(ctx);
    if (etch_render_window(ctx, etch_rgba8(12, 12, 12, 255), window) != ETCH_WINDOW_RENDER_SUBMITTED) return 4;
    report_submitted();
    /* Keep the SDL canvas/device alive while the browser presents this frame. */
    return 0;
}
