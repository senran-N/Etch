// Shared desktop integration regression, exercised by sandbox [20] and Studio [S16].
#include <cmath>
#include <cstdio>
#include <cstring>

static bool verify_desktop_checks(etch::Context* restore) noexcept {
    using namespace etch;
    Context* test=create_context({.headless=true}); if(!test) return false;
    set_current_context(test); bool ok=true;
    const auto check=[&](bool pass,int line) noexcept {if(!pass){ok=false;std::fprintf(stderr,"desktop check line %d failed\n",line);}};
    bool disabled=false, checked=false, toggled=false, modal=false; int hits=0, combo=0;
    bool show_numeric=true, show_numeric2=false, combo_changed=false, numeric2_changed=false;
    bool show_external_input=false;
    char external_text[64]={};
    float dv2=5;
    char modal_text[64]={}; TextInputResult modal_input={};
    bool ended=false,vertical=false;
    float sv=.25f,dv=2,slider_min=0,slider_max=1,slider_step=.1f; uint32_t tab=id_index(id("desktop_test"),102); bool closed=false; bool menu_hit=false;
    const Str items[]={str_lit("First"),str_lit("Second"),str_lit("Third")};
    const uint32_t dock=id_index(id("desktop_test"),200),p1=id_index(id("desktop_test"),201),p2=id_index(id("desktop_test"),202),p3=id_index(id("desktop_test"),203);
    uint32_t root=dock_reset_root(dock);
    check(dock_add_pane(dock,root,{.id=p1,.title=str_lit("Alpha"),.closable=true}),__LINE__);
    check(dock_add_pane(dock,root,{.id=p2,.title=str_lit("Beta"),.closable=true}),__LINE__);
    check(dock_add_pane(dock,root,{.id=p3,.title=str_lit("Gamma"),.closable=true}),__LINE__);
    const auto step=[&](Vec2 point=Vec2{-1,-1},bool down=false,uint32_t key=0,bool right=false,uint8_t clicks=1,float dpi=1.f) noexcept {
        begin_frame(test,{.viewport_w=800,.viewport_h=800,.dpi_scale=dpi,.dt_seconds=1.f/60,.pointer_pos=point,.pointer_down=down,.right_pointer_down=right,.pointer_clicks=clicks,.key_pressed_code=key});
        begin_box({.axis=Axis::Col,.width=Sizing::fixed(800),.height=Sizing::fixed(800),.gap=4});
        if(begin_menu_bar({.id=id_index(id("desktop_test"),300)})) {
            if(begin_menu({.id=id_index(id("desktop_test"),301),.label=str_lit("File")})) {menu_hit|=menu_item({.id=id_index(id("desktop_test"),303),.label=str_lit("Open")});end_menu();}
            if(begin_menu({.id=id_index(id("desktop_test"),302),.label=str_lit("View")})) {menu_hit|=menu_item({.id=id_index(id("desktop_test"),304),.label=str_lit("Grid")});end_menu();}end_menu_bar();
        }
        begin_box({.id=id_index(id("desktop_test"),99),.width=Sizing::fit(),.height=Sizing::fit()});
        hits+=button({.id=id_index(id("desktop_test"),100),.label=str_lit("Action"),.disabled=disabled}) ? 1:0;
        set_tooltip(id_index(id("desktop_test"),100),{.text=str_lit("Action hint"),.delay_seconds=.05f});
        end_box();
        set_tooltip(id_index(id("desktop_test"),99),{.text=str_lit("Outer hint"),.delay_seconds=.05f});
        checkbox({.id=id_index(id("desktop_test"),101),.label=str_lit("Check"),.checked=&checked});
        toggle_switch({.id=id_index(id("desktop_test"),104),.label=str_lit("Toggle"),.value=&toggled});
        progress_bar({.id=id_index(id("desktop_test"),105),.fraction=.6f,.overlay_text=str_lit("60%"),.height=Sizing::fixed(18)});
        if(begin_tab_bar({.id=id_index(id("desktop_test"),106),.active_tab=&tab})) {
            tab_item({.id=id_index(id("desktop_test"),102),.label=str_lit("One")});closed|=tab_item({.id=id_index(id("desktop_test"),103),.label=str_lit("Two"),.closable=true}).closed;end_tab_bar();
        }
        slider({.id=id_index(id("desktop_test"),107),.value=&sv,.min_value=slider_min,.max_value=slider_max,.step=slider_step,.height_px=vertical?130.f:26.f,.vertical=vertical,.change_ended=&ended});
        if(show_numeric) drag_value({.id=id_index(id("desktop_test"),108),.value=&dv,.min_value=0,.max_value=100,.speed=.5f});
        numeric2_changed=false;
        if(show_numeric2) numeric2_changed=drag_value({.id=id_index(id("desktop_test"),118),.value=&dv2,.min_value=0,.max_value=100,.speed=.5f});
        if(show_external_input) text_input({.id=id_index(id("desktop_test"),119),.buffer=external_text,.capacity=sizeof(external_text)});
        combo_changed=combo_box({.id=id_index(id("desktop_test"),109),.selected_index=&combo,.items=items,.width=Sizing::fixed(240)});
        if(begin_popup({.id=id_index(id("desktop_test"),110)})) {menu_item({.id=id_index(id("desktop_test"),111),.label=str_lit("Popup action")});end_popup();}
        if(begin_context_menu(id_index(id("desktop_test"),112),id_index(id("desktop_test"),105))) {menu_item({.id=id_index(id("desktop_test"),113),.label=str_lit("Context action")});end_context_menu();}
        begin_dock_space({.id=dock,.width=Sizing::fixed(800),.height=Sizing::fixed(400)});
        while(next_dock_pane()) { text(str_lit("Dock content")); } end_dock_space();
        if(begin_modal({.id=id_index(id("desktop_test"),114),.open=&modal,.title=str_lit("Modal")})) {
            button({.id=id_index(id("desktop_test"),115),.label=str_lit("First")});
            modal_input=text_input({.id=id_index(id("desktop_test"),117),.buffer=modal_text,.capacity=sizeof(modal_text)});
            button({.id=id_index(id("desktop_test"),116),.label=str_lit("Last")});end_modal();
        }
        end_box();end_frame(test);
    };
    const auto center=[](uint32_t id) noexcept {Rect r=element_bounds(id);return Vec2{r.x+r.w*.5f,r.y+r.h*.5f};};
    const auto click=[&](uint32_t id) noexcept {Vec2 p=center(id);step(p,true);step(p,false);};
    step();step();click(id_index(id("desktop_test"),100));check(hits==1,__LINE__);
    request_focus(id_index(id("desktop_test"),100));step({},false,SDLK_SPACE);check(hits==2,__LINE__);
    // A disabled button relinquishes its own focus without choosing a replacement.
    const uint32_t action=id_index(id("desktop_test"),100), other=id_index(id("desktop_test"),101);
    check(focused(action),__LINE__);
    disabled=true;step();check(focused_id()==0,__LINE__);
    disabled=false;step();check(focused_id()==0,__LINE__);
    request_focus(other);step();check(focused(other),__LINE__);
    disabled=true;step();check(focused(other),__LINE__);
    disabled=false;step();check(focused(other),__LINE__);
    disabled=true;click(id_index(id("desktop_test"),100));request_focus(id_index(id("desktop_test"),100));step({},false,SDLK_SPACE);check(hits==2,__LINE__);disabled=false;
    click(id_index(id("desktop_test"),101));click(id_index(id("desktop_test"),104));check(checked && toggled,__LINE__);
    click(id_index(id("desktop_test"),103));check(tab==id_index(id("desktop_test"),103),__LINE__);click(id_index(id_index(id("desktop_test"),103),0x2302));check(closed,__LINE__);
    Rect sr=element_bounds(id_index(id("desktop_test"),107));step({sr.x+sr.w*.4f,sr.y+10},true);step({sr.x+sr.w*.7f,sr.y+10},true);step({sr.x+sr.w*.7f,sr.y+10},false);
    check(std::fabs(sv-.7f)<.01f,__LINE__);request_focus(id_index(id("desktop_test"),107));step({},false,SDLK_RIGHT);check(std::fabs(sv-.8f)<.01f,__LINE__);
    slider_max=100;slider_step=1;sv=50;
    step({},false,SDLK_PAGEUP);check(sv==60 && ended,__LINE__);
    step({},false,SDLK_PAGEDOWN);check(sv==50 && ended,__LINE__);
    SDL_Event adjust{};adjust.type=SDL_EVENT_KEY_DOWN;adjust.key.down=true;adjust.key.key=SDLK_RIGHT;
    process_event(test,adjust);step();check(sv==51 && !ended,__LINE__);
    adjust.key.repeat=true;process_event(test,adjust);step();check(sv==52 && !ended,__LINE__);
    adjust.type=SDL_EVENT_KEY_UP;adjust.key.down=false;adjust.key.repeat=false;
    process_event(test,adjust);step();check(sv==52 && ended,__LINE__);
    step();check(!ended,__LINE__);
    vertical=true;step();sr=element_bounds(id_index(id("desktop_test"),107));
    step({sr.x+10,sr.y+17},true);check(sv==100 && !ended,__LINE__);
    step({sr.x+10,sr.y+sr.h-1},true);check(sv==0 && !ended,__LINE__);
    step({sr.x+10,sr.y+sr.h-1},false);check(ended,__LINE__);
    vertical=false;step();
    slider_max=10;slider_step=3;sv=9;
    step({},false,SDLK_RIGHT);check(sv==10,__LINE__);
    step({},false,SDLK_LEFT);check(sv==9,__LINE__);
    step({},false,SDLK_DOWN);check(sv==6,__LINE__);
    step({},false,SDLK_UP);check(sv==9,__LINE__);
    slider_max=3;step();check(sv==3,__LINE__);
    slider_min=-5;slider_max=5;slider_step=3;sv=5;
    step({},false,SDLK_LEFT);check(sv==4,__LINE__);
    sv=-8;step();check(sv==-5,__LINE__);
    slider_min=0;slider_max=1;slider_step=.1f;sv=.8f;
    Vec2 dp=center(id_index(id("desktop_test"),108));step(dp,true);step({dp.x+20,dp.y},true);step({dp.x+20,dp.y},false);check(dv>2,__LINE__);
    dv=12.5f;dp=center(id_index(id("desktop_test"),108));step(dp,true,0,false,2);step(dp,false);SDL_Event ev={};ev.type=SDL_EVENT_TEXT_INPUT;ev.text.text="42";process_event(test,ev);step();step({},false,SDLK_RETURN);check(std::fabs(dv-42)<.01f,__LINE__);
    dp=center(id_index(id("desktop_test"),108));step(dp,true,0,false,2);step(dp,false);ev.text.text="77";process_event(test,ev);step();step({},false,SDLK_ESCAPE);check(std::fabs(dv-42)<.01f,__LINE__);
    request_focus(id_index(id("desktop_test"),108));step({},false,SDLK_RETURN);
    ev.text.text="23";process_event(test,ev);step({},false,SDLK_RETURN);check(std::fabs(dv-23)<.01f,__LINE__);
    // SDL keys during composition belong to the IME, not the inline editor.
    const uint32_t numeric=id_index(id("desktop_test"),108);
    request_focus(numeric);step({},false,SDLK_RETURN);
    ev.text.text="61";process_event(test,ev);step();
    const float caret_width=ime_cursor_rect(test).w;
    SDL_Event editing={};editing.type=SDL_EVENT_TEXT_EDITING;editing.edit.text="nihao";editing.edit.start=5;
    SDL_Event ime_key={};ime_key.type=SDL_EVENT_KEY_DOWN;ime_key.key.down=true;ime_key.key.key=SDLK_RETURN;
    process_event(test,editing);process_event(test,ime_key);step();
    check(focused(numeric) && std::fabs(dv-23)<.01f && ime_cursor_rect(test).w>caret_width,__LINE__);
    ime_key.key.key=SDLK_ESCAPE;process_event(test,editing);process_event(test,ime_key);step();
    check(focused(numeric) && std::fabs(dv-23)<.01f && std::fabs(ime_cursor_rect(test).w-caret_width)<.01f,__LINE__);
    ime_key.key.key=SDLK_RETURN;process_event(test,ime_key);step();
    check(!focused(numeric) && std::fabs(dv-61)<.01f,__LINE__);
    const uint32_t numeric2=id_index(id("desktop_test"),118);
    request_focus(numeric);step({},false,SDLK_RETURN);
    check(focused(numeric) && has_text_selection(numeric),__LINE__);
    show_numeric=false;step();
    show_numeric2=true;step();request_focus(numeric2);step({},false,SDLK_RETURN);
    check(focused(numeric2) && has_text_selection(numeric2),__LINE__);
    ev.text.text="37";process_event(test,ev);step({},false,SDLK_RETURN);
    check(numeric2_changed && !focused(numeric2) && std::fabs(dv2-37)<.01f && std::fabs(dv-61)<.01f,__LINE__);
    // A focus handoff can acquire the shared editor before end_frame expires its previous owner.
    show_numeric=true;step();request_focus(numeric);step({},false,SDLK_RETURN);
    check(focused(numeric) && has_text_selection(numeric),__LINE__);
    show_numeric=false;request_focus(numeric2);step({},false,SDLK_RETURN);
    check(focused(numeric2) && has_text_selection(numeric2),__LINE__);
    ev.text.text="48";process_event(test,ev);step({},false,SDLK_RETURN);
    check(numeric2_changed && !focused(numeric2) && std::fabs(dv2-48)<.01f,__LINE__);
    // Reverse emission order: numeric takes ownership before numeric2 can commit.
    show_numeric=true;step();request_focus(numeric2);step({},false,SDLK_KP_ENTER);
    check(focused(numeric2) && has_text_selection(numeric2),__LINE__);
    ev.text.text="84";process_event(test,ev);step();
    request_focus(numeric);step({},false,SDLK_RETURN);
    check(numeric2_changed && std::fabs(dv2-84.f)<.01f && focused(numeric) && has_text_selection(numeric),__LINE__);
    ev.text.text="99";process_event(test,ev);step();step({},false,SDLK_ESCAPE);
    check(!focused(numeric) && std::fabs(dv-61.f)<.01f && std::fabs(dv2-84.f)<.01f,__LINE__);
    show_numeric2=false;step();
    click(id_index(id("desktop_test"),109));step();check(is_popup_open(id_index(id_index(id("desktop_test"),109),0x2304)),__LINE__);click(id_index(id_index(id_index(id("desktop_test"),109),0x2304),2));check(combo==1 && !is_popup_open(id_index(id_index(id("desktop_test"),109),0x2304)),__LINE__);
    const uint32_t combo_id=id_index(id("desktop_test"),109),combo_popup=id_index(combo_id,0x2304);
    request_focus(combo_id);step({},false,SDLK_RETURN);
    check(is_popup_open(combo_popup) && !combo_changed && combo==1,__LINE__);
    step({},false,SDLK_DOWN);step({},false,SDLK_RETURN);
    check(combo_changed && combo==2 && !is_popup_open(combo_popup),__LINE__);
    step({},false,SDLK_RETURN);step({},false,SDLK_UP);step({},false,SDLK_KP_ENTER);
    check(combo_changed && combo==1 && !is_popup_open(combo_popup),__LINE__);
    step({},false,SDLK_RETURN);step({},false,SDLK_DOWN);step({},false,SDLK_SPACE);
    check(!combo_changed && combo==1 && !is_popup_open(combo_popup),__LINE__);
    step({},false,SDLK_RETURN);step({},false,SDLK_DOWN);click(combo_id);
    check(!combo_changed && combo==1 && !is_popup_open(combo_popup),__LINE__);
    // Dropdown keys stay with the combo or its items, including during IME composition.
    show_external_input=true;step();
    const uint32_t external_input=id_index(id("desktop_test"),119);
    const uint32_t combo_keys[]={SDLK_DOWN,SDLK_RETURN};
    for(uint32_t key : combo_keys) {
        request_focus(combo_id);step({},false,SDLK_RETURN);
        check(is_popup_open(combo_popup),__LINE__);
        request_focus(external_input);step({},false,key);
        check(!combo_changed && combo==1 && !is_popup_open(combo_popup) && focused(external_input),__LINE__);
        request_focus(combo_id);step({},false,SDLK_RETURN);
        check(is_popup_open(combo_popup),__LINE__);
        request_focus(external_input);
        process_event(test,editing);ime_key.key.key=key;process_event(test,ime_key);step();
        check(!combo_changed && combo==1 && !is_popup_open(combo_popup) && focused(external_input),__LINE__);
        editing.edit.text="";process_event(test,editing);step();editing.edit.text="nihao";
    }
    show_external_input=false;request_focus(0);step();
    open_popup(id_index(id("desktop_test"),110),{500,20});step();step();check(is_popup_open(id_index(id("desktop_test"),110)),__LINE__);step({790,790},true);step({790,790},false);check(!is_popup_open(id_index(id("desktop_test"),110)),__LINE__);
    Vec2 pp=center(id_index(id("desktop_test"),105));step(pp,false,0,true);step(pp,false);check(is_popup_open(id_index(id("desktop_test"),112)),__LINE__);step({790,790},true);step({790,790},false);check(!is_popup_open(id_index(id("desktop_test"),112)),__LINE__);
    click(id_index(id_index(id("desktop_test"),301),0x2303));step();check(is_popup_open(id_index(id("desktop_test"),301)),__LINE__);step(center(id_index(id_index(id("desktop_test"),302),0x2303)));step();check(!is_popup_open(id_index(id("desktop_test"),301)) && is_popup_open(id_index(id("desktop_test"),302)),__LINE__);click(id_index(id("desktop_test"),304));check(menu_hit && !is_popup_open(id_index(id("desktop_test"),302)),__LINE__);
    modal=true;step();step();request_focus(id_index(id("desktop_test"),116));step({},false,SDLK_TAB);check(focused(id_index(id("desktop_test"),115)),__LINE__);step({},false,SDLK_ESCAPE);check(!modal,__LINE__);
    modal=true;step();step();request_focus(id_index(id("desktop_test"),117));step();
    process_event(test,editing);step();check(modal && modal_input.focused && modal_input.composing,__LINE__);
    ime_key.key.key=SDLK_ESCAPE;process_event(test,editing);process_event(test,ime_key);step();
    check(modal && modal_input.focused && !modal_input.composing,__LINE__);
    process_event(test,ime_key);step();check(!modal,__LINE__);
    modal=true;step({},false,0,false,1,2.f);
    const Rect backdrop=element_bounds(id_index(id_index(id("desktop_test"),114),0x2306));
    check(std::fabs(backdrop.w-400)<.01f && std::fabs(backdrop.h-400)<.01f,__LINE__);
    step({},false,SDLK_ESCAPE);check(!modal,__LINE__);
    step();const Vec2 tip=center(id_index(id("desktop_test"),100));for(int i=0;i<50;++i)step(tip);
    check(element_bounds(id_index(id_index(id("desktop_test"),100),0x2305)).w>0 && element_bounds(id_index(id_index(id("desktop_test"),99),0x2305)).w<=0 && frame_stats(test).idle_sleeping,__LINE__);
    // Real pointer payloads exercise split/merge, pruning and same-leaf reordering.
    const auto drag=[&](uint32_t pane,Vec2 to) noexcept {
        Vec2 from=center(id_index(pane,0xD300));step(from,true);step({from.x+8,from.y+8},true);step(to,true);step(to,false);step();step();
    };
    uint32_t leaf=dock_find_pane_leaf(dock,p1);Rect lr=element_bounds(id_index(dock,0xD200+leaf));
    drag(p3,{lr.x+lr.w*.5f+32,lr.y+lr.h*.5f});check(dock_find_pane_leaf(dock,p3)!=dock_find_pane_leaf(dock,p1),__LINE__);
    leaf=dock_find_pane_leaf(dock,p1);lr=element_bounds(id_index(dock,0xD200+leaf));
    drag(p2,{lr.x+lr.w*.5f,lr.y+lr.h*.5f+32});check(dock_find_pane_leaf(dock,p2)!=dock_find_pane_leaf(dock,p1),__LINE__);
    leaf=dock_find_pane_leaf(dock,p1);lr=element_bounds(id_index(dock,0xD200+leaf));drag(p2,{lr.x+lr.w*.5f,lr.y+lr.h*.5f});check(dock_find_pane_leaf(dock,p2)==dock_find_pane_leaf(dock,p1),__LINE__);
    const Rect tr=element_bounds(id_index(p1,0xD300));drag(p2,{tr.x+2,tr.y+tr.h*.5f});check(element_bounds(id_index(p2,0xD300)).x<element_bounds(id_index(p1,0xD300)).x,__LINE__);
    click(id_index(p2,0xD301));step();check(!dock_is_pane_open(dock,p2),__LINE__);
    // Scoped IDs, intra-frame fast click, consuming Escape on stacked modals, and z-index hierarchy.
    {
        check(SheetDesc{}.z_index < ModalDesc{}.z_index && ModalDesc{}.z_index < PopupDesc{}.z_index && PopupDesc{}.z_index < TooltipDesc{}.z_index, __LINE__);
        push_id(id("row_a")); const uint32_t sa = scoped_id(id("del")); pop_id();
        push_id(id("row_b")); const uint32_t sb = scoped_id(id("del")); pop_id();
        check(sa != 0u && sb != 0u && sa != sb && sa != id("del"), __LINE__);

        // Intra-frame fast press+release via SDL events must trigger clicked().
        const Vec2 bp = center(id_index(id("desktop_test"), 100));
        const int before_hits = hits;
        SDL_Event dn = {}, up = {};
        dn.type = SDL_EVENT_MOUSE_BUTTON_DOWN; dn.button.button = SDL_BUTTON_LEFT; dn.button.down = true; dn.button.clicks = 1; dn.button.x = bp.x; dn.button.y = bp.y;
        up.type = SDL_EVENT_MOUSE_BUTTON_UP;   up.button.button = SDL_BUTTON_LEFT; up.button.down = false; up.button.clicks = 1; up.button.x = bp.x; up.button.y = bp.y;
        process_event(test, dn); process_event(test, up);
        step(Vec2{NAN, NAN});
        check(hits == before_hits + 1, __LINE__);

        // Stacked modals: single Escape must dismiss ONLY the topmost modal.
        bool m1 = true, m2 = true;
        auto step_modals = [&](uint32_t k = 0) noexcept {
            begin_frame(test, {.viewport_w = 800, .viewport_h = 800, .dt_seconds = 1.f/60, .key_pressed_code = k});
            begin_box({.width = Sizing::fixed(800), .height = Sizing::fixed(800)});
            if (begin_modal({.id = id("stack_m1"), .open = &m1, .title = str_lit("Outer")})) {
                if (begin_modal({.id = id("stack_m2"), .open = &m2, .title = str_lit("Inner")})) {
                    end_modal();
                }
                end_modal();
            }
            end_box(); end_frame(test);
        };
        step_modals(); step_modals();
        step_modals(SDLK_ESCAPE);
        check(m1 && !m2, __LINE__);
        step_modals(SDLK_ESCAPE);
        check(!m1 && !m2, __LINE__);
    }
    // Concentric corners + frameless TitleBar & Win11 WindowCaptionButtons checks.
    {
        const Corners outer = {12.0f, 8.0f, 4.0f, 1.0f};
        const Corners inner = Corners::concentric(outer, 4.0f);
        check(inner.tl == 8.0f && inner.tr == 4.0f && inner.br == 0.0f && inner.bl == 0.0f, __LINE__);

        set_window_chrome({.enabled = true, .resizable = true, .border_thickness = 6.0f, .corner_size = 12.0f});
        const uint32_t tb_id = id("craft_tb");
        const uint32_t cap_id = id("craft_cap");
        WindowCaptionButtonsResult cap_res = {};
        auto step_tb = [&](Vec2 pt = Vec2{-1.0f, -1.0f}, bool down = false) noexcept {
            begin_frame(test, {.viewport_w = 800, .viewport_h = 400, .dt_seconds = 1.f/60, .pointer_pos = pt, .pointer_down = down});
            begin_box({.axis = Axis::Col, .width = Sizing::fixed(800), .height = Sizing::fixed(400), .window_drag_passthrough = true});
            if (begin_title_bar({.id = tb_id, .height_px = 36.0f})) {
                text(str_lit("Craft Window"), {.wrap = false});
                box({.width = Sizing::grow()});
                cap_res = window_caption_buttons({.id = cap_id, .height_px = 36.0f, .post_close_event = false});
                end_title_bar();
            }
            end_box();
            end_frame(test);
        };
        step_tb();
        const Rect tb_r = element_bounds(tb_id);
        const Rect min_r = element_bounds(id_index(cap_id, 0xC4B001u));
        const Rect max_r = element_bounds(id_index(cap_id, 0xC4B002u));
        const Rect cls_r = element_bounds(id_index(cap_id, 0xC4B003u));
        check(tb_r.h == 36.0f && min_r.w == 46.0f && max_r.w == 46.0f && cls_r.w == 46.0f, __LINE__);
        check(evaluate_window_hit(test, {100.0f, 18.0f}) == WindowHit::Caption, __LINE__);
        check(evaluate_window_hit(test, {max_r.x + 23.0f, max_r.y + 18.0f}) == WindowHit::Maximize, __LINE__);
        check(evaluate_window_hit(test, {cls_r.x + 23.0f, cls_r.y + 18.0f}) == WindowHit::Client, __LINE__);
        const Vec2 cls_pt = {cls_r.x + 23.0f, cls_r.y + 18.0f};
        step_tb(cls_pt, true);
        step_tb(cls_pt, false);
        check(cap_res.close_clicked && !cap_res.minimize_clicked && !cap_res.maximize_clicked, __LINE__);
        set_window_chrome({.enabled = false});
    }
    // Tier 2A: Accessible hover+focus+Escape element-anchored tooltips, Tab keyboard nav (LTR+RTL),
    //          and Menu keyboard nav + cascading submenus (begin_sub_menu / end_sub_menu).
    {
        // A. Accessible Tooltip: keyboard focus trigger, element-anchored below target, hoverable tooltip, Escape dismiss & re-arm
        const uint32_t tt_btn = id("t2a_tt_btn");
        const uint32_t tt_other = id("t2a_tt_other");
        const uint32_t tt_box = id_index(tt_btn, 0x2305u);
        auto step_tt = [&](Vec2 pt = {-10.0f, -10.0f}, uint32_t key = 0u) noexcept {
            begin_frame(test, {.viewport_w = 600, .viewport_h = 400, .dt_seconds = 0.05f,
                               .pointer_pos = pt, .key_pressed_code = key});
            begin_box({.axis = Axis::Col, .width = Sizing::fixed(400), .height = Sizing::fixed(300), .padding = Padding::all(40), .gap = 12});
            button({.id = tt_btn, .label = str_lit("Focusable")});
            set_tooltip(tt_btn, {.text = str_lit("Keyboard accessible tooltip"), .delay_seconds = 0.05f});
            button({.id = tt_other, .label = str_lit("Other")});
            end_box();
            end_frame(test);
        };
        request_focus(0);
        step_tt();
        step_tt();
        // Press Tab to keyboard-focus tt_btn -> tooltip appears anchored below tt_btn (not at pointer {-10,-10}!)
        step_tt({-10.0f, -10.0f}, SDLK_TAB);
        step_tt({-10.0f, -10.0f});
        const Rect btn_r = element_bounds(tt_btn);
        const Rect tip_r = element_bounds(tt_box);
        check(keyboard_focus_visible(tt_btn) && tip_r.w > 20.0f && tip_r.y >= btn_r.y + btn_r.h, __LINE__);
        // Press Escape -> dismisses tooltip immediately and stays dismissed while focus remains
        step_tt({-10.0f, -10.0f}, SDLK_ESCAPE);
        step_tt({-10.0f, -10.0f});
        check(element_bounds(tt_box).w <= 0.0f, __LINE__);
        // Tab away to tt_other (re-arms), then hover tt_btn -> shows after delay, then hover tooltip box itself -> stays open!
        step_tt({-10.0f, -10.0f}, SDLK_TAB);
        step_tt({-10.0f, -10.0f});
        const Vec2 btn_mid = {btn_r.x + btn_r.w * 0.5f, btn_r.y + btn_r.h * 0.5f};
        for (int f = 0; f < 5; ++f) step_tt(btn_mid);
        const Rect hov_tip_r = element_bounds(tt_box);
        check(hov_tip_r.w > 20.0f, __LINE__);
        // A theme can choose an inverse tooltip surface. Check the submitted
        // pixels, not just the presence of the accessibility node or its box.
        const Theme saved = theme(test);
        Theme inverse = Theme::light();
        inverse.bg_tooltip = Color::black();
        inverse.text_primary = Color::black();
        set_theme(inverse, test);
        step_tt(btn_mid);
        const Rect inv_r = element_bounds(tt_box);
        check(inv_r.w > 20.f && inv_r.h > 16.f && render_headless_pixels(test, {
            .frame_width=600, .frame_height=400,
            .x=uint32_t(inv_r.x + 5), .y=uint32_t(inv_r.y + 5),
            .width=uint32_t(inv_r.w - 10), .height=uint32_t(inv_r.h - 10),
            .receive=[](const uint8_t* rgba, uint32_t w, uint32_t h, uint32_t pitch, void*) noexcept {
                uint32_t ink = 0, paper = 0;
                for (uint32_t y = 0; y < h; ++y) for (uint32_t x = 0; x < w; ++x) {
                    uint8_t v = rgba[y * pitch + x * 4];
                    if (v > 140) ++ink;
                    if (v < 40) ++paper;
                }
                return ink > 16 && paper > ink;
            }}), __LINE__);
        set_theme(saved, test);
        // Moving pointer across the 6px bridge corridor between trigger and tooltip MUST keep tooltip open (WCAG 1.4.13)!
        const Vec2 bridge_mid = {btn_r.x + btn_r.w * 0.5f, (btn_r.y + btn_r.h + hov_tip_r.y) * 0.5f};
        step_tt(bridge_mid);
        step_tt(bridge_mid);
        check(element_bounds(tt_box).w > 20.0f, __LINE__);
        const Vec2 tip_mid = {hov_tip_r.x + hov_tip_r.w * 0.5f, hov_tip_r.y + hov_tip_r.h * 0.5f};
        step_tt(tip_mid);
        step_tt(tip_mid);
        check(element_bounds(tt_box).w > 20.0f, __LINE__);
        // Moving pointer outside the bridge corridor horizontally dismisses tooltip cleanly.
        step_tt({btn_r.x - 40.0f, bridge_mid.y});
        step_tt({btn_r.x - 40.0f, bridge_mid.y});
        check(element_bounds(tt_box).w <= 0.0f, __LINE__);
        step_tt({-10.0f, -10.0f});
        step_tt({-10.0f, -10.0f});

        // B. Tab Bar keyboard navigation: Left/Right/Home/End skipping disabled tabs + RTL inversion
        const uint32_t tb_bar = id("t2a_tabs");
        const uint32_t t1 = id("t2a_tab_1"), t2_dis = id("t2a_tab_2"), t3 = id("t2a_tab_3"), t4 = id("t2a_tab_4");
        uint32_t active_t = t1;
        auto step_tabs = [&](uint32_t key = 0u) noexcept {
            begin_frame(test, {.viewport_w = 500, .viewport_h = 200, .dt_seconds = 1.f/60.f, .key_pressed_code = key});
            if (begin_tab_bar({.id = tb_bar, .active_tab = &active_t})) {
                tab_item({.id = t1, .label = str_lit("One")});
                tab_item({.id = t2_dis, .label = str_lit("Disabled"), .disabled = true});
                tab_item({.id = t3, .label = str_lit("Three")});
                tab_item({.id = t4, .label = str_lit("Four")});
                end_tab_bar();
            }
            button({.id=id("after_tabs"),.label=str_lit("Continue")});
            end_frame(test);
        };
        active_t = t3;
        request_focus(0);
        step_tabs();step_tabs(SDLK_TAB);check(focused(t3), __LINE__);
        step_tabs(SDLK_TAB);check(focused(id("after_tabs")), __LINE__);
        active_t = t1;
        set_layout_direction(test, LayoutDirection::Ltr);
        request_focus(t1);
        step_tabs();
        step_tabs(SDLK_RIGHT); // skips disabled t2_dis -> t3!
        check(active_t == t3 && focused(t3), __LINE__);
        step_tabs(SDLK_END);
        check(active_t == t4 && focused(t4), __LINE__);
        step_tabs(SDLK_HOME);
        check(active_t == t1 && focused(t1), __LINE__);
        // RTL: Left advances forward (t1 -> t3), Right goes backward (t3 -> t1)
        set_layout_direction(test, LayoutDirection::Rtl);
        step_tabs(SDLK_LEFT);
        check(active_t == t3 && focused(t3), __LINE__);
        step_tabs(SDLK_RIGHT);
        check(active_t == t1 && focused(t1), __LINE__);
        reset_layout_direction(test);

        // C. Menu keyboard nav + cascading begin_sub_menu / end_sub_menu
        const uint32_t m_bar = id("t2a_mbar"), m_file = id("t2a_mfile");
        const uint32_t mi_new = id("t2a_mi_new"), mi_dis = id("t2a_mi_dis"), m_export = id("t2a_sub_export");
        const uint32_t mi_pdf = id("t2a_mi_pdf"), mi_png = id("t2a_mi_png"), mi_quit = id("t2a_mi_quit");
        bool hit_new = false, hit_pdf = false, hit_png = false, hit_quit = false;
        bool export_disabled = false;
        auto step_menu = [&](Vec2 pt = {-10.0f, -10.0f}, bool down = false, uint32_t key = 0u) noexcept {
            begin_frame(test, {.viewport_w = 600, .viewport_h = 400, .dt_seconds = 1.f/60.f,
                               .pointer_pos = pt, .pointer_down = down, .key_pressed_code = key});
            if (begin_menu_bar({.id = m_bar})) {
                if (begin_menu({.id = m_file, .label = str_lit("File")})) {
                    hit_new |= menu_item({.id = mi_new, .label = str_lit("New")});
                    (void)menu_item({.id = mi_dis, .label = str_lit("Disabled"), .disabled = true});
                    if (begin_sub_menu({.id = m_export, .label = str_lit("Export"), .disabled = export_disabled})) {
                        hit_pdf |= menu_item({.id = mi_pdf, .label = str_lit("PDF")});
                        hit_png |= menu_item({.id = mi_png, .label = str_lit("PNG")});
                        end_sub_menu();
                    }
                    hit_quit |= menu_item({.id = mi_quit, .label = str_lit("Quit")});
                    end_menu();
                }
                end_menu_bar();
            }
            end_frame(test);
        };
        step_menu();
        open_popup(m_file, {20.0f, 32.0f});
        step_menu();
        check(is_popup_open(m_file), __LINE__);
        // Down -> New, Down -> skips Disabled -> Export, Right -> opens Export submenu anchored right!
        step_menu({-10.0f, -10.0f}, false, SDLK_DOWN);
        step_menu({-10.0f, -10.0f}, false, SDLK_DOWN);
        step_menu({-10.0f, -10.0f}, false, SDLK_RIGHT);
        step_menu();
        check(is_popup_open(m_file) && is_popup_open(m_export), __LINE__);
        const Rect parent_r = element_bounds(m_file);
        const Rect sub_r = element_bounds(m_export);
        check(sub_r.x >= parent_r.x + parent_r.w - 2.0f, __LINE__);
        // Escape closes ONLY the submenu, keeping parent File menu open!
        step_menu({-10.0f, -10.0f}, false, SDLK_ESCAPE);
        check(is_popup_open(m_file) && !is_popup_open(m_export), __LINE__);
        // Right re-opens Export submenu, Left closes ONLY submenu!
        step_menu({-10.0f, -10.0f}, false, SDLK_RIGHT);
        step_menu();
        check(is_popup_open(m_file) && is_popup_open(m_export), __LINE__);
        step_menu({-10.0f, -10.0f}, false, SDLK_LEFT);
        check(is_popup_open(m_file) && !is_popup_open(m_export), __LINE__);
        // Right opens Export (auto-highlights PDF), Down -> PNG, Enter activates PNG and closes ENTIRE menu chain!
        step_menu({-10.0f, -10.0f}, false, SDLK_RIGHT);
        step_menu();
        step_menu({-10.0f, -10.0f}, false, SDLK_DOWN);
        step_menu({-10.0f, -10.0f}, false, SDLK_RETURN);
        check(hit_png && !hit_pdf && !hit_new && !hit_quit && !is_popup_open(m_file) && !is_popup_open(m_export), __LINE__);
        // Open File menu again, press End -> Quit, Enter -> activates Quit and closes menu!
        open_popup(m_file, {20.0f, 32.0f});
        step_menu();
        step_menu({-10.0f, -10.0f}, false, SDLK_END);
        step_menu({-10.0f, -10.0f}, false, SDLK_RETURN);
        check(hit_quit && !is_popup_open(m_file), __LINE__);
        // Disabling a previously open submenu MUST close its popup immediately so parent menu handles Escape cleanly!
        open_popup(m_file, {20.0f, 32.0f});
        step_menu();
        step_menu({-10.0f, -10.0f}, false, SDLK_DOWN);
        step_menu({-10.0f, -10.0f}, false, SDLK_DOWN);
        step_menu({-10.0f, -10.0f}, false, SDLK_RIGHT);
        step_menu();
        check(is_popup_open(m_file) && is_popup_open(m_export), __LINE__);
        export_disabled = true;
        step_menu();
        check(is_popup_open(m_file) && !is_popup_open(m_export), __LINE__);
        step_menu({-10.0f, -10.0f}, false, SDLK_ESCAPE);
        check(!is_popup_open(m_file) && !is_popup_open(m_export), __LINE__);
        export_disabled = false;
        request_focus(0);

        // D. Tier 3A: Clipboard image PNG write/read round-trip (custom stride + invalid rejection)
        {
            uint8_t bad_px[16] = {};
            check(!set_clipboard_image(nullptr, 2u, 2u), __LINE__);
            check(!set_clipboard_image(bad_px, 0u, 2u), __LINE__);
            check(!set_clipboard_image(bad_px, 2u, 0u), __LINE__);
            check(!set_clipboard_image(bad_px, 8193u, 2u), __LINE__);
            check(!set_clipboard_image(bad_px, 2u, 2u, 4u), __LINE__); // pitch < width*4

            // 3x2 RGBA image packed into 20-byte rows (12 active bytes + 8 garbage padding bytes per row).
            constexpr uint32_t kW = 3u, kH = 2u, kPitch = 20u;
            uint8_t padded[kH * kPitch] = {};
            std::memset(padded, 0xCC, sizeof(padded));
            const uint8_t expected[kW * kH * 4u] = {
                255u,   0u,   0u, 255u,    0u, 255u,   0u, 200u,    0u,   0u, 255u, 128u,
                 12u,  34u,  56u, 255u,  250u, 240u,  10u,  64u,   99u, 111u, 222u, 255u,
            };
            std::memcpy(padded + 0u * kPitch, expected + 0u * kW * 4u, kW * 4u);
            std::memcpy(padded + 1u * kPitch, expected + 1u * kW * 4u, kW * 4u);

            check(set_clipboard_image(padded, kW, kH, kPitch), __LINE__);
            check(has_clipboard_mime(str_lit("image/png")), __LINE__);
            begin_frame(test, {.viewport_w = 200, .viewport_h = 100});
            const ClipboardImageData img = get_clipboard_image();
            check(img.bytes != nullptr && img.size_bytes > 8u &&
                  img.mime_type.length == 9u && std::memcmp(img.mime_type.chars, "image/png", 9u) == 0 &&
                  img.bytes[0] == 0x89u && img.bytes[1] == 'P' && img.bytes[2] == 'N' && img.bytes[3] == 'G', __LINE__);
            DecodedImage dec = {};
            const bool dec_ok = img.bytes && decode_image_memory(img.bytes, img.size_bytes, &dec);
            check(dec_ok && dec.rgba != nullptr && dec.width == kW && dec.height == kH &&
                  std::memcmp(dec.rgba, expected, sizeof(expected)) == 0, __LINE__);
            free_decoded_image(&dec);
            end_frame(test);

            // Tightly-packed default pitch (row_pitch_bytes = 0) round-trip.
            check(set_clipboard_image(expected, kW, kH, 0u), __LINE__);
            begin_frame(test, {.viewport_w = 200, .viewport_h = 100});
            const ClipboardImageData img2 = get_clipboard_image();
            DecodedImage dec2 = {};
            check(img2.bytes != nullptr && decode_image_memory(img2.bytes, img2.size_bytes, &dec2) &&
                  dec2.width == kW && dec2.height == kH &&
                  std::memcmp(dec2.rgba, expected, sizeof(expected)) == 0, __LINE__);
            free_decoded_image(&dec2);
            end_frame(test);

            // Setting plain clipboard text in headless mode must clear stale MIME PNG store.
            check(set_clipboard_text("fresh_plain_text"), __LINE__);
            check(!has_clipboard_mime(str_lit("image/png")), __LINE__);
            begin_frame(test, {.viewport_w = 200, .viewport_h = 100});
            const ClipboardImageData cleared_img = get_clipboard_image();
            const Str plain_back = get_clipboard_text();
            check(cleared_img.bytes == nullptr && cleared_img.size_bytes == 0u &&
                  plain_back.length == 16u && std::memcmp(plain_back.chars, "fresh_plain_text", 16u) == 0, __LINE__);
            end_frame(test);
        }

        // E. Tier 3A: Cross-window drag payload & MIME drag transfer across two distinct SDL_Window views on one Context
        {
            const bool video_ready = (SDL_WasInit(SDL_INIT_VIDEO) != 0u) || SDL_InitSubSystem(SDL_INIT_VIDEO);
            SDL_Window* win_a = video_ready ? SDL_CreateWindow("Etch Drag A", 320, 200, SDL_WINDOW_HIDDEN) : nullptr;
            SDL_Window* win_b = video_ready ? SDL_CreateWindow("Etch Drag B", 320, 200, SDL_WINDOW_HIDDEN) : nullptr;
            if (win_a && win_b) {
                const uint32_t src_a = id("t3a_xwin_src_a");
                const uint32_t dst_b = id("t3a_xwin_dst_b");
                constexpr uint32_t kCrossKind = id("t3a_xwin_kind");
                const SDL_WindowID id_a = SDL_GetWindowID(win_a);
                const SDL_WindowID id_b = SDL_GetWindowID(win_b);
                auto send_mouse = [&](SDL_WindowID wid, uint32_t type, float x, float y) noexcept {
                    SDL_Event ev = {};
                    ev.type = type;
                    if (type == SDL_EVENT_MOUSE_MOTION) {
                        ev.motion.windowID = wid;
                        ev.motion.x = x;
                        ev.motion.y = y;
                    } else {
                        ev.button.windowID = wid;
                        ev.button.button = SDL_BUTTON_LEFT;
                        ev.button.down = (type == SDL_EVENT_MOUSE_BUTTON_DOWN);
                        ev.button.clicks = 1u;
                        ev.button.x = x;
                        ev.button.y = y;
                    }
                    process_event(test, ev);
                };
                // Prime layout bounds in both windows.
                begin_window_frame(test, win_a, 0.0f);
                box({.id = src_a, .width = Sizing::fixed(120), .height = Sizing::fixed(60)});
                end_window_frame(test);
                begin_window_frame(test, win_b, 0.0f);
                box({.id = dst_b, .width = Sizing::fixed(140), .height = Sizing::fixed(60)});
                end_window_frame(test);

                // 1. Standard DragPayload: begin in Window A, peek in Window B, release in Window A (capture), accept in Window B!
                static constexpr uint8_t kCrossBytes[6] = {'X', 'W', 'I', 'N', 'D', '!'};
                send_mouse(id_a, SDL_EVENT_MOUSE_BUTTON_DOWN, 30.0f, 20.0f);
                begin_window_frame(test, win_a, 0.0f);
                check(begin_drag_payload(src_a, kCrossKind, str_lit("CrossCard"), kCrossBytes, 6u, 0xCAFEBABEull, 77u), __LINE__);
                check(is_dragging_payload(kCrossKind), __LINE__);
                box({.id = src_a, .width = Sizing::fixed(120), .height = Sizing::fixed(60)});
                end_window_frame(test);

                send_mouse(id_b, SDL_EVENT_MOUSE_MOTION, 40.0f, 25.0f);
                begin_window_frame(test, win_b, 0.0f);
                DragPayloadView pv = {};
                check(is_dragging_payload(kCrossKind) && peek_drag_payload(&pv, kCrossKind) &&
                      pv.u64 == 0xCAFEBABEull && pv.u32 == 77u && pv.size == 6u &&
                      pv.data != nullptr && std::memcmp(pv.data, kCrossBytes, 6u) == 0, __LINE__);
                box({.id = dst_b, .width = Sizing::fixed(140), .height = Sizing::fixed(60)});
                end_window_frame(test);

                // Release on Window A (renders first, does NOT accept), then Window B MUST accept on its frame!
                send_mouse(id_a, SDL_EVENT_MOUSE_BUTTON_UP, 30.0f, 20.0f);
                begin_window_frame(test, win_a, 0.0f);
                box({.id = src_a, .width = Sizing::fixed(120), .height = Sizing::fixed(60)});
                end_window_frame(test);

                begin_window_frame(test, win_b, 0.0f);
                DragPayloadView av = {};
                check(accept_drag_payload(dst_b, kCrossKind, &av) &&
                      av.u64 == 0xCAFEBABEull && av.u32 == 77u && av.size == 6u &&
                      std::memcmp(av.data, kCrossBytes, 6u) == 0, __LINE__);
                check(!accept_drag_payload(dst_b, kCrossKind, &av), __LINE__);
                box({.id = dst_b, .width = Sizing::fixed(140), .height = Sizing::fixed(60)});
                end_window_frame(test);

                // 2. MIME drag payload: begin in Window A, release directly on Window B (no prior press on B!), accept in Window B!
                static constexpr uint8_t kMimeDat[4] = {'T', '3', 'A', '!'};
                const MimeDragEntry m_ent = {.mime_type = str_lit("application/x-etch"), .bytes = kMimeDat, .size = 4u};
                send_mouse(id_a, SDL_EVENT_MOUSE_BUTTON_DOWN, 30.0f, 20.0f);
                begin_window_frame(test, win_a, 0.0f);
                check(begin_mime_drag_payload(src_a, str_lit("MimeXWin"), std::span<const MimeDragEntry>(&m_ent, 1u)), __LINE__);
                box({.id = src_a, .width = Sizing::fixed(120), .height = Sizing::fixed(60)});
                end_window_frame(test);

                send_mouse(id_b, SDL_EVENT_MOUSE_BUTTON_UP, 40.0f, 25.0f);
                begin_window_frame(test, win_b, 0.0f);
                MimeDragEntry m_peek = {}, m_acc = {};
                check(mime_drag_format_count() == 1u &&
                      peek_mime_drag_entry(str_lit("APPLICATION/X-ETCH"), &m_peek) &&
                      m_peek.size == 4u && std::memcmp(m_peek.bytes, kMimeDat, 4u) == 0, __LINE__);
                check(accept_mime_drag_payload(dst_b, str_lit("application/x-etch"), &m_acc) &&
                      m_acc.size == 4u && std::memcmp(m_acc.bytes, kMimeDat, 4u) == 0, __LINE__);
                check(!accept_mime_drag_payload(dst_b, str_lit("application/x-etch"), &m_acc), __LINE__);
                box({.id = dst_b, .width = Sizing::fixed(140), .height = Sizing::fixed(60)});
                end_window_frame(test);

                // 3. Escape cancels active cross-window drag cleanly.
                send_mouse(id_a, SDL_EVENT_MOUSE_BUTTON_DOWN, 30.0f, 20.0f);
                begin_window_frame(test, win_a, 0.0f);
                check(begin_drag_payload(src_a, kCrossKind, str_lit("CancelMe"), nullptr, 0u, 1u, 2u), __LINE__);
                end_window_frame(test);
                SDL_Event esc = {};
                esc.type = SDL_EVENT_KEY_DOWN;
                esc.key.windowID = id_b;
                esc.key.key = SDLK_ESCAPE;
                process_event(test, esc);
                check(!is_dragging_payload(kCrossKind), __LINE__);
                send_mouse(id_a, SDL_EVENT_MOUSE_BUTTON_UP, 30.0f, 20.0f);

                // 4. Non-owner window rendering 2+ frames after release must NOT clear drop_pending before destination renders,
                //    and a third non-owner window C cannot steal B's drop.
                SDL_Window* win_c = SDL_CreateWindow("Etch Drag C", 320, 200, SDL_WINDOW_HIDDEN);
                if (win_c) {
                    const uint32_t dst_c = id("t3a_xwin_dst_c");
                    begin_window_frame(test, win_c, 0.0f);
                    box({.id = dst_c, .width = Sizing::fixed(140), .height = Sizing::fixed(60)});
                    end_window_frame(test);

                    send_mouse(id_a, SDL_EVENT_MOUSE_BUTTON_DOWN, 30.0f, 20.0f);
                    begin_window_frame(test, win_a, 0.0f);
                    check(begin_drag_payload(src_a, kCrossKind, str_lit("HoldDrop"), kCrossBytes, 6u, 0x11223344ull, 88u), __LINE__);
                    box({.id = src_a, .width = Sizing::fixed(120), .height = Sizing::fixed(60)});
                    end_window_frame(test);

                    send_mouse(id_b, SDL_EVENT_MOUSE_MOTION, 40.0f, 25.0f);
                    send_mouse(id_a, SDL_EVENT_MOUSE_BUTTON_UP, 30.0f, 20.0f);

                    // Window A renders TWO frames before B renders; drop must survive!
                    for (int af = 0; af < 2; ++af) {
                        begin_window_frame(test, win_a, 0.0f);
                        box({.id = src_a, .width = Sizing::fixed(120), .height = Sizing::fixed(60)});
                        end_window_frame(test);
                    }
                    // Window C tries to steal drop -> MUST be rejected!
                    begin_window_frame(test, win_c, 0.0f);
                    DragPayloadView cv = {};
                    check(!accept_drag_payload(dst_c, kCrossKind, &cv), __LINE__);
                    box({.id = dst_c, .width = Sizing::fixed(140), .height = Sizing::fixed(60)});
                    end_window_frame(test);
                    // Window B finally renders -> MUST accept cleanly!
                    begin_window_frame(test, win_b, 0.0f);
                    DragPayloadView bv = {};
                    check(accept_drag_payload(dst_b, kCrossKind, &bv) && bv.u32 == 88u, __LINE__);
                    box({.id = dst_b, .width = Sizing::fixed(140), .height = Sizing::fixed(60)});
                    end_window_frame(test);

                    // 5. Drag A -> over B -> back to A -> release must clear B's stale pointer and reject B drop.
                    send_mouse(id_a, SDL_EVENT_MOUSE_BUTTON_DOWN, 30.0f, 20.0f);
                    begin_window_frame(test, win_a, 0.0f);
                    check(begin_drag_payload(src_a, kCrossKind, str_lit("BackToA"), kCrossBytes, 6u, 1u, 99u), __LINE__);
                    box({.id = src_a, .width = Sizing::fixed(120), .height = Sizing::fixed(60)});
                    end_window_frame(test);
                    send_mouse(id_b, SDL_EVENT_MOUSE_MOTION, 40.0f, 25.0f);
                    send_mouse(id_a, SDL_EVENT_MOUSE_MOTION, 200.0f, 150.0f); // cursor returned to A -> clears B!
                    send_mouse(id_a, SDL_EVENT_MOUSE_BUTTON_UP, 200.0f, 150.0f);
                    begin_window_frame(test, win_a, 0.0f);
                    box({.id = src_a, .width = Sizing::fixed(120), .height = Sizing::fixed(60)});
                    end_window_frame(test);
                    begin_window_frame(test, win_b, 0.0f);
                    DragPayloadView stale_v = {};
                    check(!accept_drag_payload(dst_b, kCrossKind, &stale_v), __LINE__);
                    box({.id = dst_b, .width = Sizing::fixed(140), .height = Sizing::fixed(60)});
                    end_window_frame(test);

                    release_window(test, win_c);
                    SDL_DestroyWindow(win_c);
                }

                // 6. Cross-window interactive DockSpace drag transfer (A renders first -> no premature tear-off -> B transfers pane)
                //    + DockTearOffEvent::screen_pos in true screen coordinates!
                {
                    SDL_SetWindowPosition(win_a, 120, 90);
                    SDL_SetWindowPosition(win_b, 500, 90);
                    const uint32_t xdk_a = id("w4a_xwin_dk_a");
                    const uint32_t xdk_b = id("w4a_xwin_dk_b");
                    const uint32_t xp1 = id("w4a_xwin_p1");
                    const uint32_t xp2 = id("w4a_xwin_p2");
                    const uint32_t xp3 = id("w4a_xwin_p3");
                    auto run_xdk = [&](SDL_Window* w, uint32_t dk_id, uint32_t query_pane = 0u, Rect* out_tab_r = nullptr) noexcept {
                        begin_window_frame(test, w, 0.0f);
                        begin_dock_space({.id = dk_id, .width = Sizing::fixed(260), .height = Sizing::fixed(160)});
                        while (next_dock_pane() != 0u) {
                            box({.width = Sizing::grow(), .height = Sizing::grow()});
                        }
                        end_dock_space();
                        if (query_pane != 0u && out_tab_r) {
                            *out_tab_r = element_bounds(id_index(query_pane, 0xD300u));
                        }
                        end_window_frame(test);
                    };
                    begin_window_frame(test, win_a, 0.0f);
                    const uint32_t ra = dock_reset_root(xdk_a);
                    check(ra != 0u &&
                          dock_add_pane(xdk_a, ra, {.id = xp1, .title = str_lit("Tab1")}) &&
                          dock_add_pane(xdk_a, ra, {.id = xp2, .title = str_lit("Tab2")}), __LINE__);
                    end_window_frame(test);
                    begin_window_frame(test, win_b, 0.0f);
                    const uint32_t rb = dock_reset_root(xdk_b);
                    check(rb != 0u && dock_add_pane(xdk_b, rb, {.id = xp3, .title = str_lit("Dst")}), __LINE__);
                    end_window_frame(test);
                    Rect t1_r = {};
                    run_xdk(win_a, xdk_a);
                    run_xdk(win_a, xdk_a, xp1, &t1_r);
                    run_xdk(win_b, xdk_b);
                    check(t1_r.w > 0.0f && t1_r.h > 0.0f, __LINE__);

                    // Grab Tab1 in win_a, move over win_b's DockSpace, release on win_a.
                    send_mouse(id_a, SDL_EVENT_MOUSE_BUTTON_DOWN, t1_r.x + 8.0f, t1_r.y + 8.0f);
                    run_xdk(win_a, xdk_a);
                    send_mouse(id_a, SDL_EVENT_MOUSE_MOTION, t1_r.x + 24.0f, t1_r.y + 24.0f);
                    run_xdk(win_a, xdk_a);
                    send_mouse(id_b, SDL_EVENT_MOUSE_MOTION, 130.0f, 80.0f);
                    run_xdk(win_b, xdk_b);
                    send_mouse(id_a, SDL_EVENT_MOUSE_BUTTON_UP, t1_r.x + 24.0f, t1_r.y + 24.0f);
                    // Source window A renders FIRST: must NOT tear off prematurely!
                    run_xdk(win_a, xdk_a);
                    DockTearOffEvent premature = {};
                    begin_window_frame(test, win_a, 0.0f);
                    check(!dock_poll_tear_off(&premature), __LINE__);
                    end_window_frame(test);
                    // Destination window B renders NEXT: transfers xp1 from xdk_a -> xdk_b!
                    run_xdk(win_b, xdk_b);
                    begin_window_frame(test, win_a, 0.0f);
                    check(dock_find_pane_leaf(xdk_a, xp1) == 0u && dock_find_pane_leaf(xdk_a, xp2) != 0u, __LINE__);
                    end_window_frame(test);
                    begin_window_frame(test, win_b, 0.0f);
                    check(dock_find_pane_leaf(xdk_b, xp1) != 0u && dock_find_pane_leaf(xdk_b, xp3) != 0u, __LINE__);
                    end_window_frame(test);

                    // Tear off Tab2 outside win_a's DockSpace: screen_pos must equal window_pos + local_pos!
                    Rect t2_r = {};
                    run_xdk(win_a, xdk_a);
                    run_xdk(win_a, xdk_a, xp2, &t2_r);
                    check(t2_r.w > 0.0f && t2_r.h > 0.0f, __LINE__);
                    int ax = 0, ay = 0;
                    const bool got_apos = SDL_GetWindowPosition(win_a, &ax, &ay);
                    send_mouse(id_a, SDL_EVENT_MOUSE_BUTTON_DOWN, t2_r.x + 8.0f, t2_r.y + 8.0f);
                    run_xdk(win_a, xdk_a);
                    send_mouse(id_a, SDL_EVENT_MOUSE_MOTION, 560.0f, 380.0f);
                    run_xdk(win_a, xdk_a);
                    send_mouse(id_a, SDL_EVENT_MOUSE_BUTTON_UP, 560.0f, 380.0f);
                    run_xdk(win_a, xdk_a);
                    begin_window_frame(test, win_a, 0.0f);
                    DockTearOffEvent xtear = {};
                    check(dock_poll_tear_off(&xtear) && xtear.pane_id == xp2, __LINE__);
                    if (got_apos) {
                        check(std::fabs(xtear.screen_pos.x - (static_cast<float>(ax) + 560.0f)) < 2.0f &&
                              std::fabs(xtear.screen_pos.y - (static_cast<float>(ay) + 380.0f)) < 2.0f, __LINE__);
                    }
                    end_window_frame(test);
                }

                // 7. Cross-window DockSpace audit regressions (Findings 2, 3, 4):
                //    (a) Cross-window pane ID collision rejects drop instead of moving destination's own pane.
                //    (b) Stale hidden DockSpace in target window does NOT suppress tear-off.
                //    (c) Rendering source window while dragging preserves cross-window hover_ui.
                {
                    // (a) Pane ID collision across windows: win_a drags kCollId over win_b's tab kOtherId
                    //     while win_b ALREADY owns kCollId on a different leaf!
                    const uint32_t col_dk_a = id("w4b_col_dk_a");
                    const uint32_t col_dk_b = id("w4b_col_dk_b");
                    const uint32_t kCollId  = id("w4b_col_shared_pane");
                    const uint32_t kOtherId = id("w4b_col_dst_other");
                    uint32_t lb1 = 0u, lb2 = 0u;
                    auto run_col_dk = [&](SDL_Window* w, uint32_t dk_id, uint32_t q_pane = 0u, Rect* out_r = nullptr) noexcept {
                        begin_window_frame(test, w, 0.0f);
                        begin_dock_space({.id = dk_id, .width = Sizing::fixed(260), .height = Sizing::fixed(160)});
                        while (next_dock_pane() != 0u) {
                            box({.width = Sizing::grow(), .height = Sizing::grow()});
                        }
                        end_dock_space();
                        if (q_pane != 0u && out_r) {
                            *out_r = element_bounds(id_index(q_pane, 0xD300u));
                        }
                        end_window_frame(test);
                    };
                    begin_window_frame(test, win_a, 0.0f);
                    const uint32_t cra = dock_reset_root(col_dk_a);
                    check(cra != 0u && dock_add_pane(col_dk_a, cra, {.id = kCollId, .title = str_lit("SrcColl")}), __LINE__);
                    end_window_frame(test);
                    begin_window_frame(test, win_b, 0.0f);
                    const uint32_t crb = dock_reset_root(col_dk_b);
                    check(crb != 0u && dock_split_node(col_dk_b, crb, Axis::Row, 0.5f, &lb1, &lb2) &&
                          dock_add_pane(col_dk_b, lb1, {.id = kCollId, .title = str_lit("DstColl")}) &&
                          dock_add_pane(col_dk_b, lb2, {.id = kOtherId, .title = str_lit("DstOther")}), __LINE__);
                    end_window_frame(test);
                    Rect src_tab_r = {}, dst_other_r = {};
                    run_col_dk(win_a, col_dk_a);
                    run_col_dk(win_a, col_dk_a, kCollId, &src_tab_r);
                    run_col_dk(win_b, col_dk_b);
                    run_col_dk(win_b, col_dk_b, kOtherId, &dst_other_r);
                    check(src_tab_r.w > 0.0f && dst_other_r.w > 0.0f, __LINE__);

                    send_mouse(id_a, SDL_EVENT_MOUSE_BUTTON_DOWN, src_tab_r.x + 8.0f, src_tab_r.y + 8.0f);
                    run_col_dk(win_a, col_dk_a);
                    send_mouse(id_a, SDL_EVENT_MOUSE_MOTION, src_tab_r.x + 24.0f, src_tab_r.y + 24.0f);
                    run_col_dk(win_a, col_dk_a);
                    send_mouse(id_b, SDL_EVENT_MOUSE_MOTION, dst_other_r.x + 8.0f, dst_other_r.y + 8.0f);
                    run_col_dk(win_b, col_dk_b);
                    send_mouse(id_a, SDL_EVENT_MOUSE_BUTTON_UP, src_tab_r.x + 24.0f, src_tab_r.y + 24.0f);
                    run_col_dk(win_b, col_dk_b);
                    run_col_dk(win_a, col_dk_a);
                    begin_window_frame(test, win_b, 0.0f);
                    check(dock_find_pane_leaf(col_dk_b, kCollId) == lb1 &&
                          dock_find_pane_leaf(col_dk_b, kOtherId) == lb2, __LINE__);
                    end_window_frame(test);
                    begin_window_frame(test, win_a, 0.0f);
                    check(dock_find_pane_leaf(col_dk_a, kCollId) != 0u, __LINE__);
                    end_window_frame(test);
                    // Expire unaccepted drop cleanly before next check.
                    run_col_dk(win_b, col_dk_b);
                    run_col_dk(win_a, col_dk_a);

                    // (b) Stale hidden DockSpace on win_b MUST NOT suppress tear-off when dropping over win_b!
                    const uint32_t st_dk_a = id("w4b_stale_dk_a");
                    const uint32_t st_dk_b = id("w4b_stale_dk_b");
                    const uint32_t st_p1   = id("w4b_stale_p1");
                    const uint32_t st_pb   = id("w4b_stale_pb");
                    begin_window_frame(test, win_a, 0.0f);
                    const uint32_t sra = dock_reset_root(st_dk_a);
                    check(sra != 0u && dock_add_pane(st_dk_a, sra, {.id = st_p1, .title = str_lit("TearMe")}), __LINE__);
                    end_window_frame(test);
                    begin_window_frame(test, win_b, 0.0f);
                    const uint32_t srb = dock_reset_root(st_dk_b);
                    check(srb != 0u && dock_add_pane(st_dk_b, srb, {.id = st_pb, .title = str_lit("WillHide")}), __LINE__);
                    end_window_frame(test);
                    // Render st_dk_b once on win_b, then hide it on the next frame!
                    run_col_dk(win_b, st_dk_b);
                    begin_window_frame(test, win_b, 0.0f);
                    box({.width = Sizing::fixed(260), .height = Sizing::fixed(160)});
                    end_window_frame(test);
                    Rect st_r = {};
                    run_col_dk(win_a, st_dk_a);
                    run_col_dk(win_a, st_dk_a, st_p1, &st_r);
                    check(st_r.w > 0.0f && st_r.h > 0.0f, __LINE__);
                    send_mouse(id_a, SDL_EVENT_MOUSE_BUTTON_DOWN, st_r.x + 8.0f, st_r.y + 8.0f);
                    run_col_dk(win_a, st_dk_a);
                    send_mouse(id_a, SDL_EVENT_MOUSE_MOTION, 560.0f, 380.0f);
                    run_col_dk(win_a, st_dk_a);
                    send_mouse(id_b, SDL_EVENT_MOUSE_MOTION, 100.0f, 80.0f);
                    begin_window_frame(test, win_b, 0.0f);
                    box({.width = Sizing::fixed(260), .height = Sizing::fixed(160)});
                    end_window_frame(test);
                    send_mouse(id_a, SDL_EVENT_MOUSE_BUTTON_UP, 560.0f, 380.0f);
                    run_col_dk(win_a, st_dk_a);
                    begin_window_frame(test, win_a, 0.0f);
                    DockTearOffEvent stale_tear = {};
                    check(dock_poll_tear_off(&stale_tear) && stale_tear.pane_id == st_p1 &&
                          dock_find_pane_leaf(st_dk_a, st_p1) == 0u, __LINE__);
                    end_window_frame(test);

                    // (c) Rendering source window AGAIN while dragging over win_b MUST preserve hover_ui on win_b!
                    const uint32_t hv_dk_a = id("w4b_hover_dk_a");
                    const uint32_t hv_dk_b = id("w4b_hover_dk_b");
                    const uint32_t hv_p1   = id("w4b_hover_p1");
                    const uint32_t hv_pb   = id("w4b_hover_pb");
                    begin_window_frame(test, win_a, 0.0f);
                    const uint32_t hra = dock_reset_root(hv_dk_a);
                    check(hra != 0u && dock_add_pane(hv_dk_a, hra, {.id = hv_p1, .title = str_lit("HoverSrc")}), __LINE__);
                    end_window_frame(test);
                    begin_window_frame(test, win_b, 0.0f);
                    const uint32_t hrb = dock_reset_root(hv_dk_b);
                    check(hrb != 0u && dock_add_pane(hv_dk_b, hrb, {.id = hv_pb, .title = str_lit("HoverDst")}), __LINE__);
                    end_window_frame(test);
                    Rect hv_r = {};
                    run_col_dk(win_a, hv_dk_a);
                    run_col_dk(win_a, hv_dk_a, hv_p1, &hv_r);
                    run_col_dk(win_b, hv_dk_b);
                    check(hv_r.w > 0.0f && hv_r.h > 0.0f, __LINE__);
                    send_mouse(id_a, SDL_EVENT_MOUSE_BUTTON_DOWN, hv_r.x + 8.0f, hv_r.y + 8.0f);
                    run_col_dk(win_a, hv_dk_a);
                    send_mouse(id_a, SDL_EVENT_MOUSE_MOTION, hv_r.x + 24.0f, hv_r.y + 24.0f);
                    run_col_dk(win_a, hv_dk_a);
                    // Pointer hovers over win_b while button stays down.
                    send_mouse(id_b, SDL_EVENT_MOUSE_MOTION, 130.0f, 80.0f);
                    run_col_dk(win_b, hv_dk_b);
                    // Source window win_a renders ANOTHER frame while button is still held: must NOT reset hover_ui!
                    run_col_dk(win_a, hv_dk_a);
                    // Now release on win_a: drop_owner_ui must still be win_b, transferring hv_p1 -> hv_dk_b!
                    send_mouse(id_a, SDL_EVENT_MOUSE_BUTTON_UP, hv_r.x + 24.0f, hv_r.y + 24.0f);
                    run_col_dk(win_a, hv_dk_a);
                    run_col_dk(win_b, hv_dk_b);
                    begin_window_frame(test, win_a, 0.0f);
                    check(dock_find_pane_leaf(hv_dk_a, hv_p1) == 0u, __LINE__);
                    end_window_frame(test);
                    begin_window_frame(test, win_b, 0.0f);
                    check(dock_find_pane_leaf(hv_dk_b, hv_p1) != 0u && dock_find_pane_leaf(hv_dk_b, hv_pb) != 0u, __LINE__);
                    end_window_frame(test);
                }

                // 8. Wave 5A Finding 4: a DockSpace clipped by a parent container MUST NOT suppress tear-off
                //    or accept drops in its invisible clipped region, while still accepting drops in its visible area!
                {
                    const uint32_t cl_dk_a = id("w5a_clip_dk_a");
                    const uint32_t cl_dk_b = id("w5a_clip_dk_b");
                    const uint32_t cl_p1 = id("w5a_clip_p1");
                    const uint32_t cl_p2 = id("w5a_clip_p2");
                    const uint32_t cl_pb = id("w5a_clip_pb");
                    auto run_cl_a = [&](uint32_t q_pane = 0u, Rect* out_r = nullptr) noexcept {
                        begin_window_frame(test, win_a, 0.0f);
                        begin_dock_space({.id = cl_dk_a, .width = Sizing::fixed(260), .height = Sizing::fixed(160)});
                        while (next_dock_pane() != 0u) {
                            box({.width = Sizing::grow(), .height = Sizing::grow()});
                        }
                        end_dock_space();
                        if (q_pane != 0u && out_r) *out_r = element_bounds(id_index(q_pane, 0xD300u));
                        end_window_frame(test);
                    };
                    auto run_cl_b = [&]() noexcept {
                        begin_window_frame(test, win_b, 0.0f);
                        // Clip cl_dk_b (raw 260x160) to visible [0..100, 0..160]!
                        begin_box({.width = Sizing::fixed(100), .height = Sizing::fixed(160), .clip_children = true});
                        begin_dock_space({.id = cl_dk_b, .width = Sizing::fixed(260), .height = Sizing::fixed(160)});
                        while (next_dock_pane() != 0u) {
                            box({.width = Sizing::grow(), .height = Sizing::grow()});
                        }
                        end_dock_space();
                        end_box();
                        end_window_frame(test);
                    };
                    begin_window_frame(test, win_a, 0.0f);
                    const uint32_t cl_ra = dock_reset_root(cl_dk_a);
                    check(cl_ra != 0u &&
                          dock_add_pane(cl_dk_a, cl_ra, {.id = cl_p1, .title = str_lit("ClipTab1")}) &&
                          dock_add_pane(cl_dk_a, cl_ra, {.id = cl_p2, .title = str_lit("ClipTab2")}), __LINE__);
                    end_window_frame(test);
                    begin_window_frame(test, win_b, 0.0f);
                    const uint32_t cl_rb = dock_reset_root(cl_dk_b);
                    check(cl_rb != 0u && dock_add_pane(cl_dk_b, cl_rb, {.id = cl_pb, .title = str_lit("ClipDst")}), __LINE__);
                    end_window_frame(test);
                    Rect cl_t1_r = {};
                    run_cl_a();
                    run_cl_a(cl_p1, &cl_t1_r);
                    run_cl_b();
                    check(cl_t1_r.w > 0.0f, __LINE__);

                    // (a) Drop onto win_b at (180, 80) — inside cl_dk_b raw [0..260] but OUTSIDE clipped [0..100]:
                    //     win_b rendering first must NOT accept the drop, and win_a must fire tear-off (NOT suppress it)!
                    send_mouse(id_a, SDL_EVENT_MOUSE_BUTTON_DOWN, cl_t1_r.x + 8.0f, cl_t1_r.y + 8.0f);
                    run_cl_a();
                    send_mouse(id_a, SDL_EVENT_MOUSE_MOTION, cl_t1_r.x + 24.0f, cl_t1_r.y + 24.0f);
                    run_cl_a();
                    send_mouse(id_b, SDL_EVENT_MOUSE_MOTION, 180.0f, 80.0f);
                    run_cl_b();
                    send_mouse(id_a, SDL_EVENT_MOUSE_BUTTON_UP, cl_t1_r.x + 24.0f, cl_t1_r.y + 24.0f);
                    run_cl_b(); // clipped region MUST NOT accept!
                    run_cl_a(); // clipped region in dst_ui MUST NOT suppress tear-off!
                    begin_window_frame(test, win_b, 0.0f);
                    check(dock_find_pane_leaf(cl_dk_b, cl_p1) == 0u, __LINE__);
                    end_window_frame(test);
                    begin_window_frame(test, win_a, 0.0f);
                    DockTearOffEvent cl_tear = {};
                    check(dock_poll_tear_off(&cl_tear) && cl_tear.pane_id == cl_p1, __LINE__);
                    end_window_frame(test);

                    // (b) Drop cl_p2 onto win_b at (50, 80) — INSIDE visible clipped [0..100]:
                    //     win_a suppresses tear-off and win_b accepts transfer cleanly!
                    Rect cl_t2_r = {};
                    run_cl_a();
                    run_cl_a(cl_p2, &cl_t2_r);
                    send_mouse(id_a, SDL_EVENT_MOUSE_BUTTON_DOWN, cl_t2_r.x + 8.0f, cl_t2_r.y + 8.0f);
                    run_cl_a();
                    send_mouse(id_a, SDL_EVENT_MOUSE_MOTION, cl_t2_r.x + 24.0f, cl_t2_r.y + 24.0f);
                    run_cl_a();
                    send_mouse(id_b, SDL_EVENT_MOUSE_MOTION, 50.0f, 80.0f);
                    run_cl_b();
                    send_mouse(id_a, SDL_EVENT_MOUSE_BUTTON_UP, cl_t2_r.x + 24.0f, cl_t2_r.y + 24.0f);
                    run_cl_a();
                    begin_window_frame(test, win_a, 0.0f);
                    DockTearOffEvent cl_no_tear = {};
                    check(!dock_poll_tear_off(&cl_no_tear), __LINE__);
                    end_window_frame(test);
                    run_cl_b();
                    begin_window_frame(test, win_b, 0.0f);
                    check(dock_find_pane_leaf(cl_dk_b, cl_p2) != 0u, __LINE__);
                    end_window_frame(test);
                }

                release_window(test, win_b);
                release_window(test, win_a);
            } else {
                check(false, __LINE__);
            }
            if (win_b) SDL_DestroyWindow(win_b);
            if (win_a) SDL_DestroyWindow(win_a);
        }
    }
    // Wave 4A P1 regressions: DockSpace metadata persistence across transfer & JSON + desktop reduced-motion sync.
    {
        const uint32_t md_src = id("w4a_meta_dock_src");
        const uint32_t md_dst = id("w4a_meta_dock_dst");
        const uint32_t mp1 = id("w4a_meta_pane1");
        const uint32_t mp2 = id("w4a_meta_pane2");
        const Color badge_c = Color::rgba8(220, 80, 40, 255);
        begin_frame(test, {.viewport_w = 600, .viewport_h = 400, .dt_seconds = 1.f/60.f});
        const uint32_t rs = dock_reset_root(md_src);
        const uint32_t rd = dock_reset_root(md_dst);
        check(rs != 0u && rd != 0u &&
              dock_add_pane(md_src, rs, {.id = mp1, .title = str_lit("PinnedDirty"), .pinned = true, .dirty = true, .badge_color = badge_c}) &&
              dock_add_pane(md_dst, rd, {.id = mp2, .title = str_lit("Anchor")}), __LINE__);
        // Verify JSON save/load preserves pinned, dirty, and badge_color.
        char djson[4096] = {};
        const uint32_t dlen = dock_save_layout_json(md_src, djson, sizeof(djson));
        check(dlen > 0u &&
              std::strstr(djson, "\"pinned\":true") != nullptr &&
              std::strstr(djson, "\"dirty\":true") != nullptr &&
              std::strstr(djson, "\"badge_color\":") != nullptr, __LINE__);
        check(dock_load_layout_json(md_src, Str{djson, dlen, false}) && dock_is_pane_pinned(md_src, mp1), __LINE__);
        // Verify dock_transfer_pane preserves pinned/dirty/badge_color on destination dock!
        check(dock_transfer_pane(md_src, md_dst, mp1, mp2, DockZone::Center), __LINE__);
        check(dock_is_pane_pinned(md_dst, mp1), __LINE__);
        char djson2[4096] = {};
        const uint32_t dlen2 = dock_save_layout_json(md_dst, djson2, sizeof(djson2));
        check(dlen2 > 0u &&
              std::strstr(djson2, "\"pinned\":true") != nullptr &&
              std::strstr(djson2, "\"dirty\":true") != nullptr &&
              std::strstr(djson2, "\"badge_color\":") != nullptr, __LINE__);

        // Audit regression (Finding 1): dock_transfer_pane Center drop when destination tab array is at full
        // capacity (32 -> realloc to 64) must NOT dereference freed dst_target->leaf!
        {
            const uint32_t grow_src = id("w4b_grow_dk_src");
            const uint32_t grow_dst = id("w4b_grow_dk_dst");
            const uint32_t g_rs = dock_reset_root(grow_src);
            const uint32_t g_rd = dock_reset_root(grow_dst);
            check(g_rs != 0u && g_rd != 0u, __LINE__);
            uint32_t last_dst_pane = 0u;
            for (uint32_t i = 0u; i < 32u; ++i) {
                last_dst_pane = id_index(id("w4b_grow_dst_tab"), i);
                check(dock_add_pane(grow_dst, g_rd, {.id = last_dst_pane, .title = str_lit("Fill")}), __LINE__);
            }
            const uint32_t xfer_pane = id("w4b_grow_xfer_tab");
            check(dock_add_pane(grow_src, g_rs, {.id = xfer_pane, .title = str_lit("Xfer33"), .pinned = true, .dirty = true}), __LINE__);
            check(dock_transfer_pane(grow_src, grow_dst, xfer_pane, last_dst_pane, DockZone::Center), __LINE__);
            check(dock_find_pane_leaf(grow_src, xfer_pane) == 0u &&
                  dock_find_pane_leaf(grow_dst, xfer_pane) == g_rd &&
                  dock_active_pane(grow_dst, g_rd) == xfer_pane &&
                  dock_is_pane_pinned(grow_dst, xfer_pane), __LINE__);
        }

        // Wave 5A Finding 3: Left/Top pane transfer onto an inactive target tab must preserve the
        // destination leaf's original active tab on the surviving branch (matching Right/Bottom)!
        {
            const uint32_t lt_src = id("w5a_lt_dk_src");
            const uint32_t lt_dst = id("w5a_lt_dk_dst");
            const uint32_t lt_rs = dock_reset_root(lt_src);
            const uint32_t lt_rd = dock_reset_root(lt_dst);
            const uint32_t lt_act = id("w5a_lt_active_tab");
            const uint32_t lt_inact = id("w5a_lt_inactive_tab");
            const uint32_t lt_mv1 = id("w5a_lt_move_left");
            const uint32_t lt_mv2 = id("w5a_lt_move_top");
            check(lt_rs != 0u && lt_rd != 0u &&
                  dock_add_pane(lt_dst, lt_rd, {.id = lt_act, .title = str_lit("OrigActive")}) &&
                  dock_add_pane(lt_dst, lt_rd, {.id = lt_inact, .title = str_lit("TargetInactive")}) &&
                  dock_add_pane(lt_src, lt_rs, {.id = lt_mv1, .title = str_lit("LeftMove")}) &&
                  dock_add_pane(lt_src, lt_rs, {.id = lt_mv2, .title = str_lit("TopMove")}), __LINE__);
            dock_activate_pane(lt_dst, lt_act);
            check(dock_active_pane(lt_dst, lt_rd) == lt_act, __LINE__);
            check(dock_transfer_pane(lt_src, lt_dst, lt_mv1, lt_inact, DockZone::Left), __LINE__);
            const uint32_t surv_leaf1 = dock_find_pane_leaf(lt_dst, lt_act);
            check(surv_leaf1 != 0u && surv_leaf1 == dock_find_pane_leaf(lt_dst, lt_inact) &&
                  dock_active_pane(lt_dst, surv_leaf1) == lt_act, __LINE__);
            check(dock_transfer_pane(lt_src, lt_dst, lt_mv2, lt_inact, DockZone::Top), __LINE__);
            const uint32_t surv_leaf2 = dock_find_pane_leaf(lt_dst, lt_act);
            check(surv_leaf2 != 0u && surv_leaf2 == dock_find_pane_leaf(lt_dst, lt_inact) &&
                  dock_active_pane(lt_dst, surv_leaf2) == lt_act, __LINE__);
        }

        // Wave 6A Findings 2 & 3:
        // (a) Same-DockSpace Left/Top transfer onto an inactive tab preserves the destination's original active tab!
        // (b) Splitting the currently focused destination leaf (via dock_transfer_pane or dock_dock_pane) moves
        //     dock_focused_leaf() to the surviving child leaf containing the original tabs (never an internal split)!
        {
            const uint32_t sd = id("w6a_same_dk");
            const uint32_t sd_root = dock_reset_root(sd);
            uint32_t sd_l = 0u, sd_r = 0u;
            check(sd_root != 0u && dock_split_node(sd, sd_root, Axis::Row, 0.5f, &sd_l, &sd_r), __LINE__);
            const uint32_t p_act = id("w6a_sd_act"), p_inact = id("w6a_sd_inact");
            const uint32_t p_mv_l = id("w6a_sd_mv_l"), p_mv_t = id("w6a_sd_mv_t");
            check(dock_add_pane(sd, sd_r, {.id = p_act, .title = str_lit("Act")}) &&
                  dock_add_pane(sd, sd_r, {.id = p_inact, .title = str_lit("Inact")}) &&
                  dock_add_pane(sd, sd_l, {.id = p_mv_l, .title = str_lit("MvL")}) &&
                  dock_add_pane(sd, sd_l, {.id = p_mv_t, .title = str_lit("MvT")}), __LINE__);
            dock_activate_pane(sd, p_act);
            check(dock_active_pane(sd, sd_r) == p_act, __LINE__);
            // Same-DockSpace Left transfer onto inactive tab: original active tab p_act must stay active!
            check(dock_transfer_pane(sd, sd, p_mv_l, p_inact, DockZone::Left), __LINE__);
            const uint32_t surv_l = dock_find_pane_leaf(sd, p_act);
            check(surv_l != 0u && surv_l == dock_find_pane_leaf(sd, p_inact) &&
                  dock_active_pane(sd, surv_l) == p_act, __LINE__);
            // Same-DockSpace Top transfer onto inactive tab: original active tab p_act must stay active!
            check(dock_transfer_pane(sd, sd, p_mv_t, p_inact, DockZone::Top), __LINE__);
            const uint32_t surv_t = dock_find_pane_leaf(sd, p_act);
            check(surv_t != 0u && surv_t == dock_find_pane_leaf(sd, p_inact) &&
                  dock_active_pane(sd, surv_t) == p_act, __LINE__);
        }
        end_frame(test);

        // Wave 6A Finding 3: dock_focused_leaf() must remain a valid leaf holding the original tabs
        // after splitting a focused destination leaf via cross-dock transfer (Left & Right).
        {
            const uint32_t fd_src = id("w6a_foc_src");
            const uint32_t fd_dst = id("w6a_foc_dst");
            const uint32_t fd_rs = dock_reset_root(fd_src);
            const uint32_t fd_rd = dock_reset_root(fd_dst);
            const uint32_t fp_orig = id("w6a_foc_orig");
            const uint32_t fp_in1 = id("w6a_foc_in1");
            const uint32_t fp_in2 = id("w6a_foc_in2");
            check(fd_rs != 0u && fd_rd != 0u &&
                  dock_add_pane(fd_dst, fd_rd, {.id = fp_orig, .title = str_lit("Orig")}) &&
                  dock_add_pane(fd_src, fd_rs, {.id = fp_in1, .title = str_lit("In1")}) &&
                  dock_add_pane(fd_src, fd_rs, {.id = fp_in2, .title = str_lit("In2")}), __LINE__);
            // Render one frame so dock_focused_leaf(fd_dst) initializes to fd_rd.
            begin_frame(test, {.viewport_w = 400, .viewport_h = 200, .dt_seconds = 1.f/60.f});
            begin_dock_space({.id = fd_dst, .width = Sizing::fixed(360.0f), .height = Sizing::fixed(180.0f)});
            while (next_dock_pane() != 0u) {}
            end_dock_space();
            end_frame(test);
            check(dock_focused_leaf(fd_dst) == fd_rd, __LINE__);

            // Split focused leaf Left: focused leaf must follow fp_orig (NOT stay on internal split fd_rd!).
            check(dock_transfer_pane(fd_src, fd_dst, fp_in1, fp_orig, DockZone::Left), __LINE__);
            const uint32_t orig_leaf_1 = dock_find_pane_leaf(fd_dst, fp_orig);
            check(orig_leaf_1 != 0u && orig_leaf_1 != fd_rd &&
                  dock_focused_leaf(fd_dst) == orig_leaf_1 &&
                  dock_active_pane(fd_dst, dock_focused_leaf(fd_dst)) == fp_orig, __LINE__);

            // Split focused leaf Right: focused leaf must follow fp_orig again (never an internal split!).
            check(dock_transfer_pane(fd_src, fd_dst, fp_in2, fp_orig, DockZone::Right), __LINE__);
            const uint32_t orig_leaf_2 = dock_find_pane_leaf(fd_dst, fp_orig);
            check(orig_leaf_2 != 0u && orig_leaf_2 != orig_leaf_1 &&
                  dock_focused_leaf(fd_dst) == orig_leaf_2 &&
                  dock_active_pane(fd_dst, dock_focused_leaf(fd_dst)) == fp_orig, __LINE__);

            // Loading a new JSON layout must reset dock_focused_leaf() to 0 immediately (never stale leaf index!).
            const uint32_t fd_solo = id("final_foc_solo");
            const uint32_t solo_root = dock_reset_root(fd_solo);
            check(solo_root != 0u &&
                  dock_add_pane(fd_solo, solo_root, {.id = fp_orig, .title = str_lit("Solo")}), __LINE__);
            char solo_json[1024] = {};
            const uint32_t solo_len = dock_save_layout_json(fd_solo, solo_json, sizeof(solo_json));
            check(solo_len > 0u && solo_len < sizeof(solo_json), __LINE__);
            check(orig_leaf_2 > 1u && dock_load_layout_json(fd_dst, Str{solo_json, solo_len}), __LINE__);
            check(dock_focused_leaf(fd_dst) == 0u, __LINE__);
            begin_frame(test, {.viewport_w = 400, .viewport_h = 200, .dt_seconds = 1.f/60.f});
            begin_dock_space({.id = fd_dst, .width = Sizing::fixed(360.0f), .height = Sizing::fixed(180.0f)});
            while (next_dock_pane() != 0u) {}
            end_dock_space();
            end_frame(test);
            check(dock_focused_leaf(fd_dst) != 0u &&
                  dock_focused_leaf(fd_dst) == dock_find_pane_leaf(fd_dst, fp_orig), __LINE__);
        }

        // Wave 6A Finding 4: translated dock leaf drop zone must inverse-transform pointer into leaf-local coords!
        {
            const uint32_t tx_dk = id("w6a_tx_dk");
            const uint32_t tx_root = dock_reset_root(tx_dk);
            const uint32_t tx_p1 = id("w6a_tx_p1");
            const uint32_t tx_p2 = id("w6a_tx_p2");
            check(tx_root != 0u &&
                  dock_add_pane(tx_dk, tx_root, {.id = tx_p1, .title = str_lit("One")}) &&
                  dock_add_pane(tx_dk, tx_root, {.id = tx_p2, .title = str_lit("Two")}), __LINE__);
            auto run_tx_dock = [&](Vec2 ptr = {-1.0f, -1.0f}, bool down = false) noexcept {
                begin_frame(test, {.viewport_w = 500, .viewport_h = 320, .dt_seconds = 1.f/60.f,
                                   .pointer_pos = ptr, .pointer_down = down});
                push_layer({.translate = {180.0f, 80.0f}});
                begin_dock_space({.id = tx_dk, .width = Sizing::fixed(240.0f), .height = Sizing::fixed(160.0f)});
                while (next_dock_pane() != 0u) {}
                end_dock_space();
                pop_layer();
                end_frame(test);
            };
            run_tx_dock();
            // Visual leaf bounds are translated by (+180, +80) -> screen [180..420, 80..240].
            // Untransformed element_bounds(leaf) is [0..240, 0..160].
            // Drop at screen (400, 180) which is local (220, 100) -> Right zone, OUTSIDE untransformed x < 240!
            ElementGeometry tab1_geo = {};
            const uint32_t tx_tab1 = id_index(tx_p1, 0xD300u);
            check(element_geometry(tx_tab1, &tab1_geo), __LINE__);
            const Vec2 t1_pt = {tab1_geo.bounds.x + 8.0f, tab1_geo.bounds.y + 8.0f};
            run_tx_dock(t1_pt, true);
            run_tx_dock({t1_pt.x + 20.0f, t1_pt.y + 40.0f}, true); // drag past 4px threshold
            run_tx_dock({400.0f, 180.0f}, true);                   // hover translated Right zone
            run_tx_dock({400.0f, 180.0f}, false);                  // drop in translated Right zone
            check(dock_find_pane_leaf(tx_dk, tx_p1) != 0u &&
                  dock_find_pane_leaf(tx_dk, tx_p2) != 0u &&
                  dock_find_pane_leaf(tx_dk, tx_p1) != dock_find_pane_leaf(tx_dk, tx_p2), __LINE__);
        }

        // Wave 6A Finding 5: mouse motion queued AFTER SDL_EVENT_MOUSE_BUTTON_UP before begin_frame
        // must NOT change accept_drag_payload target, dock drop-zone selection, or dock tear-off!
        {
            // (a) Widget accept_drag_payload: release over target A, then move over target B before frame.
            const uint32_t d_src = id("w6a_rel_drag_src");
            const uint32_t d_a = id("w6a_rel_drop_a");
            const uint32_t d_b = id("w6a_rel_drop_b");
            constexpr uint32_t kRelKind = 0x57364101u;
            bool accepted_a = false, accepted_b = false;
            auto run_dnd = [&]() noexcept {
                begin_frame(test, {.viewport_w = 400, .viewport_h = 160, .dt_seconds = 1.f/60.f});
                begin_box({.axis = Axis::Row, .width = Sizing::fixed(360.0f), .height = Sizing::fixed(80.0f), .gap = 20.0f});
                box({.id = d_src, .width = Sizing::fixed(80.0f), .height = Sizing::fixed(60.0f), .background = Color::rgb_hex(0x334155)});
                if (dragging(d_src, 4.0f) && !is_dragging_payload(kRelKind)) {
                    (void)begin_drag_payload(d_src, kRelKind, str_lit("Item"), nullptr, 0u, 7u, 99u);
                }
                box({.id = d_a, .width = Sizing::fixed(80.0f), .height = Sizing::fixed(60.0f), .background = Color::rgb_hex(0x1E293B)});
                if (accept_drag_payload(d_a, kRelKind, nullptr)) accepted_a = true;
                box({.id = d_b, .width = Sizing::fixed(80.0f), .height = Sizing::fixed(60.0f), .background = Color::rgb_hex(0x0F172A)});
                if (accept_drag_payload(d_b, kRelKind, nullptr)) accepted_b = true;
                end_box();
                end_frame(test);
            };
            auto send_lbtn = [&](uint32_t type, float x, float y) noexcept {
                SDL_Event ev = {};
                ev.type = type;
                if (type == SDL_EVENT_MOUSE_MOTION) {
                    ev.motion.x = x;
                    ev.motion.y = y;
                } else {
                    ev.button.button = SDL_BUTTON_LEFT;
                    ev.button.x = x;
                    ev.button.y = y;
                    ev.button.clicks = 1u;
                }
                process_event(test, ev);
            };
            run_dnd();
            const Rect r_src = element_bounds(d_src);
            const Rect r_a = element_bounds(d_a);
            const Rect r_b = element_bounds(d_b);
            send_lbtn(SDL_EVENT_MOUSE_BUTTON_DOWN, r_src.x + 20.0f, r_src.y + 20.0f);
            run_dnd();
            send_lbtn(SDL_EVENT_MOUSE_MOTION, r_a.x + 20.0f, r_a.y + 20.0f);
            run_dnd();
            check(is_dragging_payload(kRelKind), __LINE__);
            // Release over A, then move over B before begin_frame!
            send_lbtn(SDL_EVENT_MOUSE_BUTTON_UP, r_a.x + 20.0f, r_a.y + 20.0f);
            send_lbtn(SDL_EVENT_MOUSE_MOTION, r_b.x + 20.0f, r_b.y + 20.0f);
            run_dnd();
            check(accepted_a && !accepted_b, __LINE__);

            // (b) Dock drop-zone & tear-off latch release pos across post-release motion:
            const uint32_t rd_dk = id("w6a_rel_dock");
            const uint32_t rd_root = dock_reset_root(rd_dk);
            const uint32_t rd_p1 = id("w6a_rel_p1");
            const uint32_t rd_p2 = id("w6a_rel_p2");
            check(rd_root != 0u &&
                  dock_add_pane(rd_dk, rd_root, {.id = rd_p1, .title = str_lit("P1")}) &&
                  dock_add_pane(rd_dk, rd_root, {.id = rd_p2, .title = str_lit("P2")}), __LINE__);
            auto run_rd_dock = [&]() noexcept {
                begin_frame(test, {.viewport_w = 500, .viewport_h = 300, .dt_seconds = 1.f/60.f});
                begin_dock_space({.id = rd_dk, .width = Sizing::fixed(240.0f), .height = Sizing::fixed(160.0f)});
                while (next_dock_pane() != 0u) {}
                end_dock_space();
                end_frame(test);
            };
            run_rd_dock();
            const Rect r_dk = element_bounds(rd_dk);
            const Rect r_t1 = element_bounds(id_index(rd_p1, 0xD300u));
            // Drag P1, release in Left drop zone of dock, then move OUTSIDE dock before begin_frame!
            send_lbtn(SDL_EVENT_MOUSE_BUTTON_DOWN, r_t1.x + 8.0f, r_t1.y + 8.0f);
            run_rd_dock();
            send_lbtn(SDL_EVENT_MOUSE_MOTION, r_dk.x + 16.0f, r_dk.y + 90.0f);
            run_rd_dock();
            send_lbtn(SDL_EVENT_MOUSE_BUTTON_UP, r_dk.x + 16.0f, r_dk.y + 90.0f);
            send_lbtn(SDL_EVENT_MOUSE_MOTION, r_dk.x + r_dk.w + 120.0f, r_dk.y + r_dk.h + 80.0f);
            run_rd_dock();
            DockTearOffEvent tear = {};
            check(!dock_poll_tear_off(&tear) &&
                  dock_find_pane_leaf(rd_dk, rd_p1) != 0u &&
                  dock_find_pane_leaf(rd_dk, rd_p2) != 0u &&
                  dock_find_pane_leaf(rd_dk, rd_p1) != dock_find_pane_leaf(rd_dk, rd_p2), __LINE__);

            // Drag P1, release OUTSIDE dock, then move BACK INSIDE dock before begin_frame -> MUST tear off!
            run_rd_dock();
            const Rect r_t1_split = element_bounds(id_index(rd_p1, 0xD300u));
            send_lbtn(SDL_EVENT_MOUSE_BUTTON_DOWN, r_t1_split.x + 8.0f, r_t1_split.y + 8.0f);
            run_rd_dock();
            send_lbtn(SDL_EVENT_MOUSE_MOTION, r_dk.x + r_dk.w + 120.0f, r_dk.y + 90.0f);
            run_rd_dock();
            send_lbtn(SDL_EVENT_MOUSE_BUTTON_UP, r_dk.x + r_dk.w + 120.0f, r_dk.y + 90.0f);
            send_lbtn(SDL_EVENT_MOUSE_MOTION, r_dk.x + 40.0f, r_dk.y + 90.0f);
            run_rd_dock();
            check(dock_poll_tear_off(&tear) && tear.pane_id == rd_p1 && tear.dock_id == rd_dk, __LINE__);

            // (c) Dock tab middle-click close uses latched middle_press_pos across same-frame motion!
            const uint32_t mc_dk = id("final_mclick_dock");
            const uint32_t mc_root = dock_reset_root(mc_dk);
            const uint32_t mc_p1 = id("final_mclick_p1");
            const uint32_t mc_p2 = id("final_mclick_p2");
            const uint32_t mc_pin = id("final_mclick_pin");
            check(mc_root != 0u &&
                  dock_add_pane(mc_dk, mc_root, {.id = mc_p1, .title = str_lit("CloseMe"), .closable = true}) &&
                  dock_add_pane(mc_dk, mc_root, {.id = mc_p2, .title = str_lit("KeepMe"), .closable = true}) &&
                  dock_add_pane(mc_dk, mc_root, {.id = mc_pin, .title = str_lit("Pinned"), .closable = true, .pinned = true}), __LINE__);
            auto run_mc_dock = [&]() noexcept {
                begin_frame(test, {.viewport_w = 500, .viewport_h = 300, .dt_seconds = 1.f/60.f});
                begin_dock_space({.id = mc_dk, .width = Sizing::fixed(320.0f), .height = Sizing::fixed(180.0f)});
                while (next_dock_pane() != 0u) {}
                end_dock_space();
                end_frame(test);
            };
            auto send_mbtn = [&](uint32_t ev_type, float x, float y) noexcept {
                SDL_Event ev = {};
                ev.type = ev_type;
                if (ev_type == SDL_EVENT_MOUSE_MOTION) {
                    ev.motion.x = x;
                    ev.motion.y = y;
                } else {
                    ev.button.button = SDL_BUTTON_MIDDLE;
                    ev.button.x = x;
                    ev.button.y = y;
                    ev.button.clicks = 1u;
                }
                process_event(test, ev);
            };
            run_mc_dock();
            const Rect r_mc_dk = element_bounds(mc_dk);
            const Rect r_mc_t1 = element_bounds(id_index(mc_p1, 0xD300u));
            const Rect r_mc_t2 = element_bounds(id_index(mc_p2, 0xD300u));
            const Rect r_mc_pin = element_bounds(id_index(mc_pin, 0xD300u));
            check(r_mc_t1.w > 8.0f && r_mc_t2.w > 8.0f && r_mc_pin.w > 8.0f, __LINE__);
            const float mc_out_x = r_mc_dk.x + r_mc_dk.w + 80.0f;
            const float mc_out_y = r_mc_dk.y + 80.0f;

            // Middle-press on closable tab + same-frame motion off tab -> MUST close mc_p1.
            send_mbtn(SDL_EVENT_MOUSE_BUTTON_DOWN, r_mc_t1.x + r_mc_t1.w * 0.5f, r_mc_t1.y + r_mc_t1.h * 0.5f);
            send_mbtn(SDL_EVENT_MOUSE_MOTION, mc_out_x, mc_out_y);
            send_mbtn(SDL_EVENT_MOUSE_BUTTON_UP, mc_out_x, mc_out_y);
            run_mc_dock();
            check(!dock_is_pane_open(mc_dk, mc_p1) && dock_is_pane_open(mc_dk, mc_p2) && dock_is_pane_open(mc_dk, mc_pin), __LINE__);

            // Middle-press OUTSIDE mc_p2 + same-frame motion ONTO mc_p2 -> MUST NOT close mc_p2.
            const Rect r_mc_t2_after = element_bounds(id_index(mc_p2, 0xD300u));
            send_mbtn(SDL_EVENT_MOUSE_BUTTON_DOWN, mc_out_x, mc_out_y);
            send_mbtn(SDL_EVENT_MOUSE_MOTION, r_mc_t2_after.x + r_mc_t2_after.w * 0.5f, r_mc_t2_after.y + r_mc_t2_after.h * 0.5f);
            send_mbtn(SDL_EVENT_MOUSE_BUTTON_UP, r_mc_t2_after.x + r_mc_t2_after.w * 0.5f, r_mc_t2_after.y + r_mc_t2_after.h * 0.5f);
            run_mc_dock();
            check(dock_is_pane_open(mc_dk, mc_p2), __LINE__);

            // Middle-press on pinned tab + same-frame motion off tab -> MUST NOT close pinned tab.
            const Rect r_mc_pin_after = element_bounds(id_index(mc_pin, 0xD300u));
            send_mbtn(SDL_EVENT_MOUSE_BUTTON_DOWN, r_mc_pin_after.x + r_mc_pin_after.w * 0.5f, r_mc_pin_after.y + r_mc_pin_after.h * 0.5f);
            send_mbtn(SDL_EVENT_MOUSE_MOTION, mc_out_x, mc_out_y);
            send_mbtn(SDL_EVENT_MOUSE_BUTTON_UP, mc_out_x, mc_out_y);
            run_mc_dock();
            check(dock_is_pane_open(mc_dk, mc_pin), __LINE__);

            // An active left-button tab drag blocks a middle-press on another tab.
            const Vec2 drag_start = {r_mc_pin_after.x + 8.0f, r_mc_pin_after.y + 8.0f};
            send_lbtn(SDL_EVENT_MOUSE_BUTTON_DOWN, drag_start.x, drag_start.y);
            run_mc_dock();
            send_lbtn(SDL_EVENT_MOUSE_MOTION, drag_start.x + 8.0f, drag_start.y);
            run_mc_dock();
            check(dragging(id_index(mc_pin, 0xD300u), 4.0f), __LINE__);
            const Vec2 middle_target = {r_mc_t2_after.x + r_mc_t2_after.w * 0.5f, r_mc_t2_after.y + r_mc_t2_after.h * 0.5f};
            send_mbtn(SDL_EVENT_MOUSE_BUTTON_DOWN, middle_target.x, middle_target.y);
            send_lbtn(SDL_EVENT_MOUSE_BUTTON_UP, drag_start.x, drag_start.y);
            send_mbtn(SDL_EVENT_MOUSE_BUTTON_UP, middle_target.x, middle_target.y);
            run_mc_dock();
            check(dock_is_pane_open(mc_dk, mc_p2), __LINE__);
        }

        // Desktop reduced-motion sync honors set_system_preferences_override when respect_reduced_motion = true,
        // and ignores it when respect_reduced_motion = false.
        {
            const uint32_t sp_id = id("w4a_rm_spring");
            const SystemPreferences rm_on = {.reduced_motion = true};
            set_system_preferences_override(test, &rm_on);
            apply_system_preferences(test, false, false, false);
            begin_frame(test, {.viewport_w = 200, .viewport_h = 100, .dt_seconds = 1.f/60.f});
            (void)spring(sp_id, 0.0f);
            end_frame(test);
            begin_frame(test, {.viewport_w = 200, .viewport_h = 100, .dt_seconds = 1.f/60.f});
            const float settled = spring(sp_id, 100.0f);
            end_frame(test);
            check(std::fabs(settled - 100.0f) < 0.01f, __LINE__);
            set_system_preferences_override(test, nullptr);

            Context* no_rm = create_context({.headless = true, .respect_reduced_motion = false});
            check(no_rm != nullptr, __LINE__);
            if (no_rm) {
                set_system_preferences_override(no_rm, &rm_on);
                apply_system_preferences(no_rm, false, false, false);
                begin_frame(no_rm, {.viewport_w = 200, .viewport_h = 100, .dt_seconds = 1.f/60.f});
                (void)spring(sp_id, 0.0f);
                end_frame(no_rm);
                begin_frame(no_rm, {.viewport_w = 200, .viewport_h = 100, .dt_seconds = 1.f/60.f});
                const float animating = spring(sp_id, 100.0f);
                end_frame(no_rm);
                check(animating > 0.0f && animating < 99.0f, __LINE__);
                destroy_context(no_rm);
                set_current_context(test);
            }
        }
    }

    // Runtime checks on the actual paint stream, including the first pointer
    // event after an idle wait, a rapid reversal, and settling back to sleep.
    {
        const uint32_t feedback_id = id("feedback_action");
        const auto sample = [&](bool inside, bool down, float dt) {
            begin_frame(test, {.viewport_w=320, .viewport_h=160, .dt_seconds=dt,
                .pointer_pos=inside ? Vec2{20, 16} : Vec2{260, 90}, .pointer_down=down});
            const auto before = interaction_feedback(feedback_id);
            button({.id=feedback_id, .variant=ButtonVariant::Ghost, .width=Sizing::fixed(100)});
            const auto after = interaction_feedback(feedback_id);
            check(before.hover == after.hover && before.press == after.press, __LINE__);
            end_frame(test);
            for (const auto& p : frame_prims(test)) {
                if ((p.style.x & 15u) == uint32_t(PrimKind::Rect) && p.bounds.z >= 99.f)
                    return int(p.style.y >> 24);
            }
            return 0;
        };
        constexpr float dt = 1.f / 60.f;
        check(sample(false, false, dt) == 0, __LINE__);
        const int start = sample(true, false, .1f);
        const int next = sample(true, false, dt);
        for (int i = 0; i < 28; ++i) sample(true, false, dt);
        const int over = sample(true, false, dt);
        const int down = sample(true, true, dt);
        const int release = sample(true, false, dt);
        const int leave = sample(false, false, dt);
        const int reverse = sample(true, false, dt);
        if (!system_preferences(test).reduced_motion) {
            check(start > 0 && start < next && next < over, __LINE__);
            check(down > over && release >= over && leave > 0 && reverse > 0, __LINE__);
        }
        for (int i = 0; i < 32; ++i) sample(false, false, dt);
        check(sample(false, false, dt) == 0 && frame_stats(test).active_animations == 0u, __LINE__);
    }
    for(int i=0;i<80;++i) step();
    check(render_headless_png(test,800,800,"etch_desktop_check.png"),__LINE__);
    const auto stats=frame_stats(test);check(stats.draw_call_count>0 && stats.draw_call_count<=32 && stats.idle_sleeping,__LINE__);
    std::remove("etch_desktop_check.png");destroy_context(test);set_current_context(restore);return ok;
}

// Private, hidden SDL windows; events go directly to this Etch instance, never to
// the desktop queue. Rendering another window is not equivalent to losing focus.
inline bool verify_command_chord_ownership() noexcept {
    using namespace etch;
    SDL_Window* a=SDL_CreateWindow("Etch chord A",96,64,SDL_WINDOW_HIDDEN);
    SDL_Window* b=SDL_CreateWindow("Etch chord B",96,64,SDL_WINDOW_HIDDEN);
    Context* ctx=create_context({.headless=true});
    bool ok=ctx && a && b;
    const auto expect=[&](bool condition, const char* label){
        if (!condition) {ok=false; std::fprintf(stderr,"command chord: %s\n",label);}
    };
    if (ok) {
        constexpr uint32_t cmd=7301, pane_a=7302, pane_b=7303;
        expect(register_command(ctx,{.id=cmd,.name=str_lit("review.chord"),.shortcut_mods=Mod_Ctrl,
            .shortcut_keycode=SDLK_K,.chord_mods=Mod_Ctrl,.chord_keycode=SDLK_C}),"register");
        const auto send_key=[&](SDL_Window* w,SDL_Keycode key) {
            SDL_Event e{}; e.type=SDL_EVENT_KEY_DOWN;e.key.windowID=SDL_GetWindowID(w);
            e.key.key=key;e.key.mod=SDL_KMOD_CTRL;process_event(ctx,e);
        };
        const auto frame=[&](SDL_Window* w,uint32_t scope=0u,uint32_t inner=0u) {
            begin_window_frame(ctx,w,1.f/60.f);
            if (!frame_in_progress(ctx)) {expect(false,"private window frame");return uint32_t(0);}
            if (scope) push_command_scope(scope);
            if (inner) push_command_scope(inner);
            const auto result=poll_triggered_command(ctx);
            if (inner) pop_command_scope();
            if (scope) pop_command_scope();
            end_window_frame(ctx); return result;
        };
        const auto key=[&](SDL_Window* w,SDL_Keycode k,uint32_t scope=0u) {
            send_key(w,k);return frame(w,scope);
        };
        const auto blur=[&](SDL_Window* w) {
            SDL_Event e{};e.type=SDL_EVENT_WINDOW_FOCUS_LOST;e.window.windowID=SDL_GetWindowID(w);process_event(ctx,e);
        };
        frame(a);frame(b);
        expect(key(a,SDLK_K)==0 && key(a,SDLK_C)==cmd,"same-window chord");
        expect(key(a,SDLK_K)==0 && key(b,SDLK_C)==0,"other window cannot finish A's chord");
        expect(key(a,SDLK_C)==cmd,"unrelated B polling does not clear A's chord");
        expect(key(a,SDLK_K)==0 && key(b,SDLK_K)==0,"two windows independently arm");
        blur(a);
        expect(key(a,SDLK_C)==0 && key(b,SDLK_C)==cmd,"focus loss cancels only its window");
        send_key(a,SDLK_K);blur(a);frame(a);
        expect(key(a,SDLK_C)==0,"a queued pre-blur prefix cannot rearm the window");
        expect(key(a,SDLK_K,pane_a)==0 && key(a,SDLK_C,pane_b)==0,"changed active command scope");
        expect(key(a,SDLK_K,pane_a)==0 && key(a,SDLK_C,pane_a)==cmd,"rebuilt identical scope remains valid");
        send_key(a,SDLK_K); expect(frame(a,pane_a,7304)==0,"arm in nested scope");
        send_key(a,SDLK_C); expect(frame(a,pane_b,7304)==0,"different ancestor behind the same inner scope");
        expect(key(a,SDLK_K)==0,"arm before rebind");
        expect(rebind_command_shortcut(ctx,cmd,Mod_Ctrl,SDLK_K,Mod_Ctrl,SDLK_X) && key(a,SDLK_X)==0,
               "a changed binding cannot finish an old prefix");
        release_window(ctx,b);release_window(ctx,a);
    }
    if(ctx)destroy_context(ctx);
    if(b)SDL_DestroyWindow(b);
    if(a)SDL_DestroyWindow(a);
    return ok;
}
