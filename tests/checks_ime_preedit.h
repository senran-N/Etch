#include <etch/etch.h>
#include <SDL3/SDL.h>
#include <initializer_list>
#include <cstdio>
#include <cstring>

inline bool verify_long_ime_preedit(bool report = false) noexcept {
    using namespace etch;
    constexpr char original[] = "A\u0915\u094D\u0924Z";
    constexpr char prefix_char[] = "\u65E5";
    constexpr char suffix[] = "MM\u0915\u094D\u0924MMMM";
    char preedit[1056] = {};
    for (uint32_t i = 0; i < 341; ++i) std::memcpy(preedit + i * 3u, prefix_char, 3u);
    constexpr uint32_t prefix = 341u * 3u;

    bool ok = true;
    for (bool is_editor : {false, true}) {
        preedit[prefix] = 0;
        Context* ctx = create_context({.headless = true, .enable_os_a11y = false});
        if (!ctx) return false;
        char field[1200] = {};
        std::memcpy(field, original, sizeof(original));
        TextBuffer document{};
        if (!init_text_buffer(&document, str_lit(original))) { destroy_context(ctx); return false; }
        const uint32_t wid = id("long-preedit");
        bool composing = false, password = false;
        uint32_t anchor = 0, caret = 0;
        const auto frame = [&](uint32_t key=0, uint16_t mods=0) {
            begin_frame(ctx, {.viewport_w=12000,.viewport_h=200,.key_mods=mods,.key_pressed_code=key});
            if (is_editor) {
                const auto r = code_editor({.id=wid,.buffer=&document,.width=Sizing::fixed(12000),.height=Sizing::fixed(100)});
                composing=r.composing; anchor=r.selection_anchor_byte; caret=r.cursor_byte;
            } else {
                const auto r = text_input({.id=wid,.buffer=field,.capacity=sizeof(field),.width=Sizing::fixed(12000),.password=password});
                composing=r.composing; anchor=r.selection_anchor_byte; caret=r.cursor_byte;
            }
            end_frame(ctx);
            return ime_cursor_rect(ctx).w;
        };
        const auto text_is = [&](const char* want) {
            if (!is_editor) return std::strcmp(field,want)==0;
            char got[1200] = {};
            const uint32_t n=text_buffer_copy_range(&document,0,text_buffer_byte_length(&document),got,sizeof(got));
            return n==std::strlen(want) && std::memcmp(got,want,n)==0;
        };
        const auto edit = [&](const char* text) {
            SDL_Event e{}; e.type=SDL_EVENT_TEXT_EDITING; e.edit.text=text; e.edit.start=-1;
            process_event(ctx,e); return frame();
        };
        const auto select = [&](uint32_t a, uint32_t c) {
            if (is_editor) code_editor_set_cursor(wid,a,c); else set_text_selection(wid,a,c);
            frame();
        };
        const auto expect = [&](bool value, const char* name) {
            if (!value) std::fprintf(stderr,"long-preedit %s: %s\n",is_editor?"editor":"field",name);
            ok &= value;
        };
        frame(); request_focus(wid); frame();
        select(1,10);
        const float short_width=edit(preedit);
        std::memcpy(preedit+prefix,suffix,sizeof(suffix));
        const float long_width=edit(preedit);
        expect(composing && text_is(original) && anchor==1 && caret==10,"preedit leaves selection and text untouched");
        if (report) std::printf("%s: short=%.1f long=%.1f logical px\n", is_editor ? "editor" : "field", short_width, long_width);
        expect(short_width>2 && long_width>short_width+5,"composition rectangle includes the appended visible glyphs");
        edit("");
        expect(!composing && text_is(original),"cancelling preedit leaves the original unchanged");
        edit(preedit);
        SDL_Event commit{}; commit.type=SDL_EVENT_TEXT_INPUT; commit.text.text=preedit; process_event(ctx,commit); frame();
        char replacement[1200]="A";
        const size_t n=std::strlen(preedit); std::memcpy(replacement+1,preedit,n); replacement[1+n]='Z';
        expect(!composing && text_is(replacement),"full IME commit replaces the selected conjunct");
        frame(SDLK_Z,Mod_Primary);
        expect(text_is(original) && anchor==1 && caret==10,"one undo restores text and selected conjunct");
        select(7,7);
        expect(anchor==1 && caret==1,"collapsed caret snaps to the GB9c cluster start");
        if (!is_editor) {
            password = true; frame(); edit(preedit);
            expect(!composing && text_is(original), "password field never exposes a composition");
        }
        expect(gpu_status(ctx)==GpuStatus::Uninitialized,"CPU-only widget test");
        free_text_buffer(&document); destroy_context(ctx);
    }
    return ok;
}
