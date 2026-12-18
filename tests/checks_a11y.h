// Shared sandbox [22], Studio [S18], and CTest semantic regression.
#include <cstdio>
#include <cstring>

static bool verify_first_frame_a11y() noexcept {
    using namespace etch;
    Context* restore = current_context();
    Context* ctx = create_context({.headless = true});
    if (!ctx) return false;
    constexpr uint32_t list_id = id("first_frame_a11y_list");
    constexpr uint32_t row_count = 3000u;
    const auto row_id = [](uint32_t index) noexcept { return id_index(list_id, index); };
    begin_frame(ctx, {.viewport_w = 640, .viewport_h = 480});
    emit_a11y_range_node(id("a11y_year"), A11yRole::SpinButton, str_lit("Year"), {}, 0, 0,
                        2026, 1900, 2100, {2, 3, 40, 20});
    begin_box({.id = list_id, .axis = Axis::Col, .width = Sizing::grow(),
               .height = Sizing::grow(), .scroll_y = true});
    for (uint32_t i = 0u; i < row_count; ++i) {
        char label[32];
        std::snprintf(label, sizeof(label), "Order %u", i + 1u);
        begin_box({.id = row_id(i), .width = Sizing::grow(), .height = Sizing::fixed(20)});
        text(str_cstr(label));
        end_box();
    }
    end_box();
    end_frame(ctx);

    const auto nodes = frame_a11y_nodes(ctx);
    const auto* list = find_a11y_node(list_id, ctx);
    const auto* last = find_a11y_node(row_id(row_count - 1u), ctx);
    ElementGeometry last_geometry = {};
    const auto* range = find_a11y_node(id("a11y_year"), ctx);
    bool ok = range && range->value_num == 2026 && range->min_value == 1900 && range->max_value == 2100 &&
        range->bounds.x == 2 && range->bounds.w == 40 && nodes.size() == 2u * row_count + 3u && list && list->role == A11yRole::ScrollArea &&
        last && last->parent_id == list_id && last->first_child_idx < nodes.size() &&
        element_geometry(last->id, &last_geometry) && last_geometry.bounds.h == 20.0f;
    if (ok) {
        const auto& label = nodes[last->first_child_idx];
        ok = label.role == A11yRole::StaticText && label.parent_id == last->id &&
            label.label.length == 10u && std::memcmp(label.label.chars, "Order 3000", 10u) == 0;
    }
    // Random-access against a committed 6,003-node tree, not its frame builders.
    for (uint32_t i = 0u; ok && i < row_count; ++i) {
        const uint32_t k = (i * 877u) % row_count; // 877 is coprime to 3000
        const auto* row = find_a11y_node(row_id(k), ctx);
        ok = row && row->parent_id == list_id && row->first_child_idx < nodes.size() &&
             nodes[row->first_child_idx].parent_id == row_id(k);
    }
    if (ok) {
        // The old span is valid while the following frame is being built, not after it is published.
        begin_frame(ctx, {.viewport_w = 640, .viewport_h = 480});
        emit_a11y_node(list_id, A11yRole::Heading, str_lit("Replacement"));
        ok = find_a11y_node(row_id(row_count - 1u), ctx) == last;
        end_frame(ctx);
        const auto* replacement = find_a11y_node(list_id, ctx);
        ok = ok && replacement && replacement->role == A11yRole::Heading &&
             !find_a11y_node(row_id(row_count - 1u), ctx);
    }
    if (!ok) std::fprintf(stderr, "first frame a11y published %zu nodes, expected %u\n",
                          nodes.size(), 2u * row_count + 3u);
    destroy_context(ctx);
    set_current_context(restore);
    return ok;
}

static bool verify_repriced_cached_a11y() noexcept {
    using namespace etch;
    Context* restore = current_context();
    Context* ctx = create_context({.headless = true});
    if (!ctx) return false;
    constexpr uint32_t group_id = id("repriced_group");
    const auto row_id = [](uint32_t slot) noexcept { return id_index(group_id, slot + 1u); };
    const auto label_id = [](uint32_t row) noexcept { return id_index(row, 1u); };
    const auto quote = [](uint32_t revision) noexcept {
        return (revision & 1u) ? str_lit("123.45") :
            str_lit("Market price 12,345.67 with a long description for the accessibility snapshot.");
    };
    bool ok = true;
    for (uint32_t frame = 0u; frame < 256u && ok; ++frame) {
        const uint32_t first = frame < 240u ? 0u : (frame / 7u) & 1u;
        const float y = static_cast<float>(frame & 3u);
        begin_frame(ctx, {.viewport_w = 640u, .viewport_h = 180u});
        begin_box({.id = group_id, .axis = Axis::Col, .padding = {.top = y}});
        for (uint32_t i = 0u; i < 2u; ++i) {
            const uint32_t slot = first ^ i;
            const uint32_t row = row_id(slot);
            const uint32_t revision = (frame + slot) / 2u;
            if (begin_cached_subtree(row, revision + 1u)) {
                begin_box({.id = row, .width = Sizing::fixed(480.0f), .height = Sizing::fixed(24.0f)});
                text(quote(revision), {.id = label_id(row)});
                end_box();
                end_cached_subtree();
            }
        }
        end_box();
        end_frame(ctx);
        const auto nodes = frame_a11y_nodes(ctx);
        const auto* group = find_a11y_node(group_id, ctx);
        uint32_t next = group ? group->first_child_idx : UINT32_MAX;
        for (uint32_t i = 0u; i < 2u; ++i) {
            const uint32_t slot = first ^ i;
            if (next >= nodes.size()) { ok = false; break; }
            const auto& row = nodes[next];
            const auto* label = find_a11y_node(label_id(row.id), ctx);
            const Str expected = quote((frame + slot) / 2u);
            ok &= row.id == row_id(slot) && row.parent_id == group_id && row.bounds.y == y + 24.0f * static_cast<float>(i) &&
                label && row.first_child_idx < nodes.size() && &nodes[row.first_child_idx] == label &&
                label->parent_id == row.id && label->label.length == expected.length &&
                std::memcmp(label->label.chars, expected.chars, expected.length) == 0 &&
                label->label.chars[expected.length] == '\0';
            next = row.next_sibling_idx;
        }
        ok &= next == UINT32_MAX;
    }
    if (!ok) std::fprintf(stderr, "Repriced cached accessibility nodes changed text, bounds, or sibling order\n");
    destroy_context(ctx);
    set_current_context(restore);
    return ok;
}

static bool verify_a11y_checks(etch::Context* restore) noexcept {
    using namespace etch;
    Context* ctx=create_context({.headless=true});if(!ctx)return false;set_current_context(ctx);
    bool ok=verify_first_frame_a11y() && verify_repriced_cached_a11y();const auto check=[&](bool pass,int line) noexcept {if(!pass){ok=false;std::fprintf(stderr,"a11y check line %d failed\n",line);}};
    // Accessibility and rendered bounds must agree on both fresh and reused snapshots.
    for (float dx : {36.f, 84.f}) {
        begin_frame(ctx, {.viewport_w=500, .viewport_h=300, .dpi_scale=1.5f});
        push_layer({.translate={dx, 12.f}});
        begin_box({.id=id("moved_cell"), .width=Sizing::fixed(150), .height=Sizing::fixed(32)});
        text(str_lit("Pinned"), {.id=id("moved_label")});
        end_box(); pop_layer(); end_frame(ctx);
        const auto* cell=find_a11y_node(id("moved_cell"),ctx);
        const auto* label=find_a11y_node(id("moved_label"),ctx);
        check(cell && label && std::fabs(cell->bounds.x-dx)<.01f && std::fabs(label->bounds.x-dx)<.01f &&
              std::fabs(label->bounds.y-12.f)<.01f,__LINE__);
    }
    const uint32_t group=id("a11y_group"),bid=id("a11y_button"),bid_after=id("a11y_btn_after"),sid=id("a11y_slider"),tid=id("a11y_text"),tid2=id("a11y_text2"),pid=id("a11y_password"),cid=id("a11y_combo"),mid=id("a11y_modal"),scrid=id("a11y_scroll"),tblid=id("a11y_table");
    float value=5;bool checked=false,modal=false;int hits=0,index=0;TextBuffer document={};check(init_text_buffer(&document,str_lit("first\nsecond")),__LINE__);char input[32]="initial",input2[32]="second",password[32]="a\xE4\xB8\xAD";
    const Str items[]={str_lit("one"),str_lit("two")};
    const TableColumnDesc tbl_cols[]={{.title=str_lit("Key"),.width=100},{.title=str_lit("Val"),.width=100}};
    bool changed=false, tree_disabled=false;
    const auto step=[&]() noexcept {
        begin_frame(ctx,{.viewport_w=640,.viewport_h=480});
        check(!frame_a11y_nodes(ctx).empty() || hits==0,__LINE__);
        begin_box({.id=group,.axis=Axis::Col,.width=Sizing::fixed(640),.height=Sizing::fixed(480)});
        char label[]="stack label";set_a11y_override({.element_id=bid,.label={label,11},.has_label=true});
        if(button({.id=bid,.label=str_lit("button")}))++hits;
        std::memset(label,'x',11);
        checkbox({.id=id("a11y_check"),.label=str_lit("check"),.checked=&checked});
        changed=slider({.id=sid,.value=&value,.min_value=0,.max_value=10,.step=1});
        text_input({.id=tid,.buffer=input,.capacity=32});text_input({.id=tid2,.buffer=input2,.capacity=32});text_input({.id=pid,.buffer=password,.capacity=32,.password=true});
        button({.id=bid_after,.label=str_lit("after")});
        code_editor({.id=id("a11y_editor"),.buffer=&document,.height=Sizing::fixed(40)});
        begin_box({.id=scrid,.axis=Axis::Col,.width=Sizing::fixed(160),.height=Sizing::fixed(40),.clip_children=true,.scroll_y=true});
        for(uint32_t si=0;si<6;++si) box({.width=Sizing::fixed(120),.height=Sizing::fixed(20)});
        end_box();
        begin_table({.id=tblid,.columns=tbl_cols,.item_count=2,.row_height_px=20,.width=Sizing::fixed(220),.height=Sizing::fixed(80),.show_scrollbar=false});
        uint32_t ridx=0;
        while(table_next_row(&ridx)){
            if(table_next_column()) text("k");
            if(table_next_column()) text("v");
        }
        end_table();
        if(begin_collapsible({.id=id("a11y_collapse"),.title=str_lit("section"),.default_open=false}).visible)end_collapsible();
        if(begin_tree_node({.id=id("a11y_tree"),.label=str_lit("branch"),.disabled=tree_disabled}).open)end_tree_node();
        combo_box({.id=cid,.selected_index=&index,.items=items});
        char val[]="stack value";set_a11y_override({.element_id=sid,.value_text={val,11},.has_value_text=true});std::memset(val,'x',11);
        if(begin_modal({.id=mid,.open=&modal,.title=str_lit("dialog")}))end_modal();
        end_box();end_frame(ctx);
    };
    step();const auto nodes=frame_a11y_nodes(ctx);check(nodes.size()>8 && frame_stats(ctx).a11y_node_count==nodes.size(),__LINE__);
    for(uint32_t i=0;i<nodes.size();++i){const auto& n=nodes[i];uint32_t traversed=0;for(uint32_t c=n.first_child_idx;c!=0xFFFFFFFFu;c=nodes[c].next_sibling_idx){if(c>=nodes.size() || ++traversed>nodes.size()){check(false,__LINE__);break;}check(nodes[c].parent_id==n.id,__LINE__);}}
    const auto* scr=find_a11y_node(scrid,ctx);check(scr && scr->role==A11yRole::ScrollArea && (scr->actions_mask & 12u)==12u,__LINE__);
    const auto* tbl=find_a11y_node(tblid,ctx);check(tbl && tbl->role==A11yRole::Table && (tbl->actions_mask & 12u)==12u,__LINE__);
    if(tbl){
        uint32_t row_cnt=0,cell_cnt=0;
        for(uint32_t r=tbl->first_child_idx;r!=0xFFFFFFFFu && r<nodes.size();r=nodes[r].next_sibling_idx){
            ++row_cnt;
            for(uint32_t c=nodes[r].first_child_idx;c!=0xFFFFFFFFu && c<nodes.size();c=nodes[c].next_sibling_idx) ++cell_cnt;
        }
        check(row_cnt==2u && cell_cnt==4u,__LINE__);
    }
    const auto* b=find_a11y_node(bid,ctx);check(b && b->role==A11yRole::Button && b->bounds.w>0 && b->bounds.h>0 && b->label.length==11 && std::memcmp(b->label.chars,"stack label",11)==0,__LINE__);
    const auto* p=find_a11y_node(pid,ctx);check(p && p->value_text.length==6 && std::memcmp(p->value_text.chars,"\xE2\x80\xA2\xE2\x80\xA2",6)==0,__LINE__);
    const auto* s=find_a11y_node(sid,ctx);check(s && s->value_text.length==11 && std::memcmp(s->value_text.chars,"stack value",11)==0,__LINE__);
    check(perform_a11y_action(bid,A11yAction::Focus,0,{},ctx),__LINE__);step();check(focused(bid),__LINE__);
    check(perform_a11y_action(bid,A11yAction::Press,0,{},ctx),__LINE__);step();check(hits==1,__LINE__);
    check(perform_a11y_action(sid,A11yAction::Increment,0,{},ctx),__LINE__);step();check(value==6 && changed,__LINE__);
    check(perform_a11y_action(sid,A11yAction::Decrement,0,{},ctx),__LINE__);step();check(value==5 && changed,__LINE__);
    check(perform_a11y_action(sid,A11yAction::SetValue,100,{},ctx),__LINE__);step();check(value==10 && changed,__LINE__);
    check(perform_a11y_action(tid,A11yAction::SetValue,0,str_lit("replacement"),ctx),__LINE__);step();check(std::strcmp(input,"replacement")==0,__LINE__);
    check(perform_a11y_action(cid,A11yAction::Expand,0,{},ctx),__LINE__);step();check(is_popup_open(id_index(cid,0x2304)),__LINE__);
    check(perform_a11y_action(cid,A11yAction::Collapse,0,{},ctx),__LINE__);step();check(!is_popup_open(id_index(cid,0x2304)),__LINE__);
    check(perform_a11y_action(id("a11y_check"),A11yAction::Press,0,{},ctx),__LINE__);step();check(checked,__LINE__);
    check(perform_a11y_action(id("a11y_tree"),A11yAction::Expand,0,{},ctx),__LINE__);step();check(is_tree_open(id("a11y_tree")),__LINE__);
    check(perform_a11y_action(id("a11y_tree"),A11yAction::Press,0,{},ctx),__LINE__);step();check(!is_tree_open(id("a11y_tree")),__LINE__);
    // A request accepted by the previous snapshot must not expand a row locked before dispatch.
    check(perform_a11y_action(id("a11y_tree"),A11yAction::Expand,0,{},ctx),__LINE__);
    tree_disabled=true;step();
    const auto* locked_tree=find_a11y_node(id("a11y_tree"),ctx);
    check(locked_tree && (locked_tree->state_flags & A11yState_Disabled) && !locked_tree->actions_mask,__LINE__);
    check(!is_tree_open(id("a11y_tree")) && !perform_a11y_action(id("a11y_tree"),A11yAction::Press,0,{},ctx),__LINE__);
    tree_disabled=false;step();check(!is_tree_open(id("a11y_tree")),__LINE__);
    check(perform_a11y_action(id("a11y_collapse"),A11yAction::Expand,0,{},ctx),__LINE__);step();check(is_collapsible_open(id("a11y_collapse")),__LINE__);
    check(perform_a11y_action(id("a11y_editor"),A11yAction::SetValue,0,str_lit("new document"),ctx),__LINE__);step();check(text_buffer_byte_length(&document)==12,__LINE__);
    check(perform_a11y_action(tid,A11yAction::Focus,0,{},ctx),__LINE__);step();check(focused(tid),__LINE__);
    {
        SDL_Event ev={};ev.type=SDL_EVENT_TEXT_INPUT;ev.text.text="Z";process_event(ctx,ev);
        check(perform_a11y_action(tid2,A11yAction::Focus,0,{},ctx),__LINE__);step();
        check(focused(tid2) && std::strcmp(input,"replacement")==0 && std::strcmp(input2,"secondZ")==0,__LINE__);
        ev.text.text="Q";process_event(ctx,ev);
        check(perform_a11y_action(bid_after,A11yAction::Focus,0,{},ctx),__LINE__);step();
        check(focused(bid_after) && std::strcmp(input2,"secondZ")==0,__LINE__);
        check(perform_a11y_action(id("a11y_editor"),A11yAction::Focus,0,{},ctx),__LINE__);step();
        check(perform_a11y_action(id("a11y_editor"),A11yAction::SetValue,0,str_lit("\r\nx"),ctx),__LINE__);
        SDL_Event home={};home.type=SDL_EVENT_KEY_DOWN;home.key.key=SDLK_HOME;home.key.mod=SDL_KMOD_SHIFT;process_event(ctx,home);
        SDL_Event copy={};copy.type=SDL_EVENT_KEY_DOWN;copy.key.key=SDLK_C;copy.key.mod=SDL_KMOD_LCTRL;process_event(ctx,copy);
        step();
        const Str ed_sel=selected_text(id("a11y_editor"));
        check(text_buffer_byte_length(&document)==2 && ed_sel.length==1 && ed_sel.chars && ed_sel.chars[0]=='x',__LINE__);
        check(perform_a11y_action(tid,A11yAction::Focus,0,{},ctx),__LINE__);step();
        SDL_Event pre={};pre.type=SDL_EVENT_TEXT_EDITING;pre.edit.text="pre";pre.edit.start=3;process_event(ctx,pre);
        check(perform_a11y_action(tid,A11yAction::SetValue,0,str_lit("undoable"),ctx),__LINE__);step();
        check(std::strcmp(input,"undoable")==0,__LINE__);
        SDL_Event bs={};bs.type=SDL_EVENT_KEY_DOWN;bs.key.key=SDLK_BACKSPACE;process_event(ctx,bs);step();
        check(std::strcmp(input,"undoabl")==0,__LINE__);
        SDL_Event undo={};undo.type=SDL_EVENT_KEY_DOWN;undo.key.key=SDLK_Z;undo.key.mod=SDL_KMOD_LCTRL;process_event(ctx,undo);step();
        check(std::strcmp(input,"undoable")==0,__LINE__);
        process_event(ctx,undo);step();
        check(std::strcmp(input,"replacement")==0,__LINE__);
        check(perform_a11y_action(id("a11y_editor"),A11yAction::Focus,0,{},ctx),__LINE__);step();
        process_event(ctx,pre);
        check(perform_a11y_action(id("a11y_editor"),A11yAction::SetValue,0,str_lit("\r\nxy"),ctx),__LINE__);step();
        process_event(ctx,bs);step();
        check(text_buffer_byte_length(&document)==2,__LINE__);
        check(perform_a11y_action(sid,A11yAction::SetValue,2,{},ctx),__LINE__);
        check(perform_a11y_action(sid,A11yAction::Increment,0,{},ctx),__LINE__);
        check(perform_a11y_action(sid,A11yAction::Increment,0,{},ctx),__LINE__);
        step();check(value==4 && changed,__LINE__);
        check(perform_a11y_action(bid,A11yAction::Press,0,{},ctx),__LINE__);
        check(perform_a11y_action(bid,A11yAction::Press,0,{},ctx),__LINE__);
        step();check(hits==2,__LINE__);step();check(hits==3,__LINE__);
    }
    modal=true;step();check(perform_a11y_action(mid,A11yAction::Dismiss,0,{},ctx),__LINE__);step();check(!modal,__LINE__);
    SDL_Window* w=SDL_CreateWindow("a11y isolation",200,100,SDL_WINDOW_HIDDEN);
    if(w) {
        const auto prior=frame_a11y_nodes(ctx);const uint32_t prior_id=prior[0].id;
        begin_window_frame(ctx,w,0.f);button({.id=id("other_window"),.label=str_lit("other")});end_frame(ctx);
        check(prior[0].id==prior_id && prior[1].id==group,__LINE__);
        check(find_a11y_node(id("other_window"),ctx,w)!=nullptr && find_a11y_node(bid,ctx,w)==nullptr,__LINE__);
        const auto first_window=frame_a11y_nodes(ctx,w);
        if(!first_window.empty()) {
            const uint32_t first_root=first_window[0].id;
            SDL_Window* second=SDL_CreateWindow("a11y second",240,120,SDL_WINDOW_HIDDEN);
            if(second) {
                begin_window_frame(ctx,second,0.f);
                check(first_window[0].id==first_root && find_a11y_node(id("other_window"),ctx,w)!=nullptr,__LINE__);
                button({.id=id("second_window"),.label=str_lit("second")});end_frame(ctx);
                const auto second_window=frame_a11y_nodes(ctx,second);
                check(!second_window.empty() && second_window[0].id!=first_root && first_window[0].id==first_root,__LINE__);
                check(find_a11y_node(id("second_window"),ctx,w)==nullptr,__LINE__);release_window(ctx,second);SDL_DestroyWindow(second);
            }else check(false,__LINE__);
        }else check(false,__LINE__);
        release_window(ctx,w);
    }else check(false,__LINE__);
    if(w)SDL_DestroyWindow(w);

    // A cached group preserves the native grid hierarchy and custom range metadata.
    for (int frame = 0; frame < 3; ++frame) {
        begin_frame(ctx, {.viewport_w = 400, .viewport_h = 150});
        if (begin_cached_subtree(id("a11y_grid_cache"), 1)) {
            begin_box({.id = id("a11y_grid"), .axis = Axis::Col});
            emit_a11y_node(id("a11y_grid"), A11yRole::Grid, str_lit("Days"));
            begin_box({.id = id("a11y_grid_row"), .axis = Axis::Row});
            emit_a11y_node(id("a11y_day"), A11yRole::GridCell, str_lit("Monday"), {}, A11yState_Selected,
                a11y_action_bit(A11yAction::Press), 0, {10, 15, 25, 20});
            emit_a11y_node(id("a11y_day_2"), A11yRole::GridCell, str_lit("Tuesday"), {}, 0, 0, 0, {35, 15, 25, 20});
            end_box();
            begin_box({.id = id("a11y_grid_row_2"), .axis = Axis::Row});
            emit_a11y_node(id("a11y_day_3"), A11yRole::GridCell, str_lit("Wednesday"), {}, 0, 0, 0, {10, 35, 25, 20});
            end_box();
            emit_a11y_range_node(id("a11y_month"), A11yRole::SpinButton, str_lit("Month"), {}, 0,
                a11y_action_bit(A11yAction::Increment), 7, 1, 12, {5, 40, 80, 20});
            end_box();
            end_cached_subtree();
        }
        end_frame(ctx);
        const auto* g = find_a11y_node(id("a11y_grid"), ctx);
        const auto* row = find_a11y_node(id("a11y_grid_row"), ctx);
        const auto* day = find_a11y_node(id("a11y_day"), ctx);
        const auto* month = find_a11y_node(id("a11y_month"), ctx);
        check(g && g->role == A11yRole::Grid && row && row->parent_id == g->id, __LINE__);
        check(day && row && day->parent_id == row->id && day->role == A11yRole::GridCell &&
            (day->state_flags & A11yState_Selected) && day->bounds.w == 25, __LINE__);
        const auto snapshot = frame_a11y_nodes(ctx);
        const auto* row2 = find_a11y_node(id("a11y_grid_row_2"), ctx);
        const auto* tue = find_a11y_node(id("a11y_day_2"), ctx);
        const auto* wed = find_a11y_node(id("a11y_day_3"), ctx);
        check(row2 && g && row2->parent_id == g->id && tue && row && tue->parent_id == row->id &&
              wed && wed->parent_id == row2->id && day && day->next_sibling_idx < snapshot.size() &&
              snapshot[day->next_sibling_idx].id == tue->id && wed->next_sibling_idx == UINT32_MAX, __LINE__);
        check(month && month->min_value == 1 && month->max_value == 12 &&
            month->value_num == 7 && month->bounds.w == 80, __LINE__);
    }

    // The first keyed override can arrive after a large sequential build.
    {
        const uint32_t first = id("a11y_late_override");
        const uint32_t future = id("a11y_future_override");
        constexpr uint32_t filler_count = 400u;
        begin_frame(ctx, {.viewport_w=640,.viewport_h=480});
        box({.id=first,.width=Sizing::fixed(40),.height=Sizing::fixed(20)});
        for (uint32_t i = 0u; i < filler_count; ++i) text("filler");
        set_a11y_override({.element_id=first,.label=str_lit("late"),.has_label=true});
        set_a11y_override({.element_id=future,.add_states=A11yState_Busy});
        for (uint32_t i = 0u; i < filler_count; ++i) text("more");
        box({.id=future,.width=Sizing::fixed(40),.height=Sizing::fixed(20)});
        emit_a11y_node(first, A11yRole::Heading, str_lit("heading"));
        end_frame(ctx);

        const auto* heading = find_a11y_node(first, ctx);
        const auto* pending = find_a11y_node(future, ctx);
        check(frame_a11y_nodes(ctx).size() == 2u * filler_count + 3u, __LINE__);
        check(heading && heading->role == A11yRole::Heading && heading->bounds.w == 40.0f &&
              heading->label.length == 4u && std::memcmp(heading->label.chars, "late", 4u) == 0, __LINE__);
        check(pending && (pending->state_flags & A11yState_Busy) != 0u, __LINE__);
    }

    {
        check(std::strcmp(a11y_role_name(A11yRole::Radio), "Radio") == 0, __LINE__);
        check(std::strcmp(a11y_role_name(A11yRole::RadioGroup), "RadioGroup") == 0, __LINE__);
        bool all_checked = true;
        begin_frame(ctx, {.viewport_w=320,.viewport_h=120});
        checkbox({.id=id("mixed"),.label=str_lit("All"),.checked=&all_checked,.indeterminate=true});
        end_frame(ctx);
        const auto* mixed = find_a11y_node(id("mixed"), ctx);
        check(mixed && (mixed->state_flags & A11yState_Mixed) && !(mixed->state_flags & A11yState_Checked), __LINE__);
    }

    // Extended semantic roles, emit_a11y_node, live announcements, and coalescing.
    {
        check(std::strcmp(a11y_role_name(A11yRole::Heading),"heading")==0,__LINE__);
        check(std::strcmp(a11y_role_name(A11yRole::Link),"link")==0,__LINE__);
        check(std::strcmp(a11y_role_name(A11yRole::Document),"document")==0,__LINE__);
        check(std::strcmp(a11y_role_name(A11yRole::Math),"math")==0,__LINE__);
        check(std::strcmp(a11y_role_name(A11yRole::Figure),"figure")==0,__LINE__);
        check(std::strcmp(a11y_role_name(A11yRole::Alert),"alert")==0,__LINE__);
        check(std::strcmp(a11y_role_name(A11yRole::Status),"status")==0,__LINE__);

        const uint32_t hid=id("a11y_heading"),lid=id("a11y_link"),did=id("a11y_doc"),mathid=id("a11y_math"),figid=id("a11y_fig"),alid=id("a11y_alert"),stid=id("a11y_status");
        begin_frame(ctx,{.viewport_w=640,.viewport_h=480});
        emit_a11y_node(hid,A11yRole::Heading,str_lit("Section Title"),str_lit(""),A11yState_None,0u,2.0f,{10,20,300,28});
        emit_a11y_node(lid,A11yRole::Link,str_lit("Docs"),str_lit("https://example.invalid"),A11yState_None,a11y_action_bit(A11yAction::Press),0.0f,{10,56,120,20});
        emit_a11y_node(did,A11yRole::Document,str_lit("Spec"),str_lit("body"),A11yState_Busy,0u,0.0f,{10,80,400,200});
        emit_a11y_node(mathid,A11yRole::Math,str_lit("E=mc^2"),str_lit(""),A11yState_None,0u,0.0f,{10,290,100,24});
        emit_a11y_node(figid,A11yRole::Figure,str_lit("Diagram"),str_lit(""),A11yState_None,0u,0.0f,{120,290,100,60});
        emit_a11y_node(alid,A11yRole::Alert,str_lit("Connection lost"),str_lit(""),A11yState_LiveAssertive|A11yState_Invalid,0u,0.0f,{10,360,240,24});
        emit_a11y_node(stid,A11yRole::Status,str_lit("Saved"),str_lit("ok"),A11yState_LivePolite,0u,0.0f,{10,390,120,24});
        announce_a11y(str_lit("First polite"),A11yLiveMode::Polite,ctx);
        A11yLiveMode prio=A11yLiveMode::Off;uint64_t seq1=0u;
        Str msg=last_a11y_announcement(&prio,&seq1,ctx);
        check(prio==A11yLiveMode::Polite && seq1>=1u && msg.length==12u && std::memcmp(msg.chars,"First polite",12)==0,__LINE__);
        announce_a11y(str_lit("Urgent alert"),A11yLiveMode::Assertive,ctx);
        uint64_t seq2=0u;
        msg=last_a11y_announcement(&prio,&seq2,ctx);
        check(prio==A11yLiveMode::Assertive && seq2==seq1+1u && msg.length==12u && std::memcmp(msg.chars,"Urgent alert",12)==0,__LINE__);
        // Same-frame polite after assertive preserves assertive priority/message
        announce_a11y(str_lit("Lower priority"),A11yLiveMode::Polite,ctx);
        uint64_t seq3=0u;
        msg=last_a11y_announcement(&prio,&seq3,ctx);
        check(prio==A11yLiveMode::Assertive && seq3==seq2 && msg.length==12u && std::memcmp(msg.chars,"Urgent alert",12)==0,__LINE__);
        end_frame(ctx);

        const auto* hn=find_a11y_node(hid,ctx);
        check(hn && hn->role==A11yRole::Heading && hn->value_num==2.0f && hn->bounds.x==10.0f && hn->bounds.w==300.0f,__LINE__);
        const auto* ln=find_a11y_node(lid,ctx);
        check(ln && ln->role==A11yRole::Link && (ln->actions_mask & a11y_action_bit(A11yAction::Press))!=0u,__LINE__);
        const auto* dn=find_a11y_node(did,ctx);
        check(dn && dn->role==A11yRole::Document && (dn->state_flags & A11yState_Busy)!=0u,__LINE__);
        const auto* an=find_a11y_node(alid,ctx);
        check(an && an->role==A11yRole::Alert && (an->state_flags & (A11yState_LiveAssertive|A11yState_Invalid))==(A11yState_LiveAssertive|A11yState_Invalid),__LINE__);
        const auto* sn=find_a11y_node(stid,ctx);
        check(sn && sn->role==A11yRole::Status && (sn->state_flags & A11yState_LivePolite)!=0u,__LINE__);
        check(find_a11y_node(mathid,ctx)!=nullptr && find_a11y_node(figid,ctx)!=nullptr,__LINE__);

        // After commit, next-frame polite announcement succeeds
        announce_a11y(str_lit("Next frame polite"),A11yLiveMode::Polite,ctx);
        uint64_t seq4=0u;
        msg=last_a11y_announcement(&prio,&seq4,ctx);
        check(prio==A11yLiveMode::Polite && seq4==seq2+1u && msg.length==17u && std::memcmp(msg.chars,"Next frame polite",17)==0,__LINE__);
    }

    // SystemPreferences live query, override, and RTL locale detection.
    {
        const SystemPreferences live=system_preferences(ctx);
        check(live.text_scale>=0.5f && live.text_scale<=4.0f && live.locale[0]!='\0',__LINE__);

        SystemPreferences ov={};
        ov.theme=SystemTheme::Dark;
        ov.high_contrast=true;
        ov.reduced_motion=true;
        ov.text_scale=1.5f;
        std::snprintf(ov.locale,sizeof(ov.locale),"ar-SA");
        set_system_preferences_override(ctx,&ov);
        const SystemPreferences got_ar=system_preferences(ctx);
        check(got_ar.theme==SystemTheme::Dark && got_ar.high_contrast && got_ar.reduced_motion &&
              got_ar.text_scale==1.5f && got_ar.layout_direction==LayoutDirection::Rtl &&
              std::strcmp(got_ar.locale,"ar-SA")==0,__LINE__);

        SystemPreferences ov_he={};
        std::snprintf(ov_he.locale,sizeof(ov_he.locale),"he-IL");
        set_system_preferences_override(ctx,&ov_he);
        check(system_preferences(ctx).layout_direction==LayoutDirection::Rtl,__LINE__);

        SystemPreferences ov_en={};
        std::snprintf(ov_en.locale,sizeof(ov_en.locale),"en-US");
        set_system_preferences_override(ctx,&ov_en);
        check(system_preferences(ctx).layout_direction==LayoutDirection::Ltr,__LINE__);

        set_system_preferences_override(ctx,nullptr);
        const SystemPreferences restored=system_preferences(ctx);
        check(std::strcmp(restored.locale,live.locale)==0 && restored.layout_direction==live.layout_direction,__LINE__);
    }

    // PointerState via synthetic SDL pen, touch, pinch, and precise wheel events.
    {
        begin_frame(ctx,{.viewport_w=640,.viewport_h=480});end_frame(ctx);

        SDL_Event pprox={};pprox.type=SDL_EVENT_PEN_PROXIMITY_IN;pprox.pproximity.which=7u;
        process_event(ctx,pprox);
        SDL_Event pdown={};pdown.type=SDL_EVENT_PEN_DOWN;pdown.ptouch.which=7u;pdown.ptouch.x=120.0f;pdown.ptouch.y=80.0f;pdown.ptouch.eraser=true;pdown.ptouch.down=true;
        process_event(ctx,pdown);
        SDL_Event ppress={};ppress.type=SDL_EVENT_PEN_AXIS;ppress.paxis.which=7u;ppress.paxis.axis=SDL_PEN_AXIS_PRESSURE;ppress.paxis.value=0.65f;ppress.paxis.pen_state=SDL_PEN_INPUT_ERASER_TIP;
        process_event(ctx,ppress);
        SDL_Event ptx={};ptx.type=SDL_EVENT_PEN_AXIS;ptx.paxis.which=7u;ptx.paxis.axis=SDL_PEN_AXIS_XTILT;ptx.paxis.value=15.0f;ptx.paxis.pen_state=SDL_PEN_INPUT_ERASER_TIP;
        process_event(ctx,ptx);
        SDL_Event pty={};pty.type=SDL_EVENT_PEN_AXIS;pty.paxis.which=7u;pty.paxis.axis=SDL_PEN_AXIS_YTILT;pty.paxis.value=-20.0f;pty.paxis.pen_state=SDL_PEN_INPUT_ERASER_TIP;
        process_event(ctx,pty);
        const PointerState pen_ps=pointer_state(ctx);
        check(pen_ps.kind==PointerKind::Pen && pen_ps.pointer_id==7u && pen_ps.pen_eraser &&
              pen_ps.pressure>0.64f && pen_ps.pressure<0.66f && pen_ps.tilt_x==15.0f && pen_ps.tilt_y==-20.0f,__LINE__);

        SDL_Event pup={};pup.type=SDL_EVENT_PEN_UP;pup.ptouch.which=7u;pup.ptouch.x=120.0f;pup.ptouch.y=80.0f;
        process_event(ctx,pup);
        check(pointer_state(ctx).pressure==0.0f,__LINE__);

        SDL_Event f1={};f1.type=SDL_EVENT_FINGER_DOWN;f1.tfinger.fingerID=101u;f1.tfinger.x=0.5f;f1.tfinger.y=0.25f;f1.tfinger.pressure=0.8f;
        process_event(ctx,f1);
        SDL_Event f2={};f2.type=SDL_EVENT_FINGER_DOWN;f2.tfinger.fingerID=102u;f2.tfinger.x=0.75f;f2.tfinger.y=0.5f;f2.tfinger.pressure=0.5f;
        process_event(ctx,f2);
        const PointerState touch_ps=pointer_state(ctx);
        check(touch_ps.kind==PointerKind::Touch && touch_ps.active_touches==2u && touch_ps.pressure==0.5f,__LINE__);
        SDL_Event f1up={};f1up.type=SDL_EVENT_FINGER_UP;f1up.tfinger.fingerID=101u;
        process_event(ctx,f1up);
        check(pointer_state(ctx).active_touches==1u,__LINE__);
        SDL_Event f2cancel={};f2cancel.type=SDL_EVENT_FINGER_CANCELED;f2cancel.tfinger.fingerID=102u;
        process_event(ctx,f2cancel);
        check(pointer_state(ctx).active_touches==0u,__LINE__);

        SDL_Event pinch={};pinch.type=SDL_EVENT_PINCH_UPDATE;pinch.pinch.scale=1.25f;
        process_event(ctx,pinch);
        SDL_Event wheel={};wheel.type=SDL_EVENT_MOUSE_WHEEL;wheel.wheel.y=0.35f;
        process_event(ctx,wheel);
        begin_frame(ctx,{.viewport_w=640,.viewport_h=480});
        const PointerState frame_ps=pointer_state(ctx);
        check(frame_ps.pinch_delta>0.24f && frame_ps.pinch_delta<0.26f && frame_ps.precise_scroll,__LINE__);
        end_frame(ctx);
        begin_frame(ctx,{.viewport_w=640,.viewport_h=480});
        const PointerState next_ps=pointer_state(ctx);
        check(next_ps.pinch_delta==0.0f && !next_ps.precise_scroll,__LINE__);
        end_frame(ctx);

        SDL_Event mm={};mm.type=SDL_EVENT_MOUSE_MOTION;mm.motion.x=50.0f;mm.motion.y=60.0f;mm.motion.state=SDL_BUTTON_LMASK;
        process_event(ctx,mm);
        const PointerState mouse_ps=pointer_state(ctx);
        check(mouse_ps.kind==PointerKind::Mouse && mouse_ps.pressure==1.0f && !mouse_ps.pen_eraser && mouse_ps.tilt_x==0.0f,__LINE__);
    }

    // apply_system_preferences (RTL Row flip, text_scale height growth, high_contrast theme).
    {
        const uint32_t rtl_row = id("a11y_e03_row");
        const uint32_t rtl_a = id("a11y_e03_child_a");
        const uint32_t rtl_b = id("a11y_e03_child_b");
        const uint32_t txt_box = id("a11y_e03_text_box");

        SystemPreferences pref = {};
        pref.theme = SystemTheme::Light;
        pref.high_contrast = false;
        pref.text_scale = 1.0f;
        std::snprintf(pref.locale, sizeof(pref.locale), "en-US");
        set_system_preferences_override(ctx, &pref);
        apply_system_preferences(ctx, true, true, true);
        check(theme(ctx).id == ThemeId::Light &&
              active_text_scale(ctx) == 1.0f &&
              active_layout_direction(ctx) == LayoutDirection::Ltr, __LINE__);

        const auto run_e03_frame = [&]() noexcept {
            begin_frame(ctx, {.viewport_w = 640, .viewport_h = 480});
            begin_box({.id = id("a11y_e03_root"), .axis = Axis::Col, .width = Sizing::fixed(640), .height = Sizing::fixed(480)});
            begin_box({.id = rtl_row, .axis = Axis::Row, .width = Sizing::fixed(300), .height = Sizing::fixed(40), .gap = 10});
            box({.id = rtl_a, .width = Sizing::fixed(60), .height = Sizing::fixed(24)});
            box({.id = rtl_b, .width = Sizing::fixed(80), .height = Sizing::fixed(24)});
            end_box();
            begin_box({.id = txt_box, .axis = Axis::Col, .width = Sizing::fit(), .height = Sizing::fit()});
            text(str_lit("Accessible Scaled Text"), {.font_size_px = 16.0f});
            end_box();
            end_box();
            end_frame(ctx);
        };

        run_e03_frame();
        const A11yNode* ltr_a = find_a11y_node(rtl_a, ctx);
        const A11yNode* ltr_b = find_a11y_node(rtl_b, ctx);
        const A11yNode* tb1 = find_a11y_node(txt_box, ctx);
        check(ltr_a && ltr_b && tb1 && ltr_a->bounds.x < ltr_b->bounds.x && tb1->bounds.h > 0.0f, __LINE__);
        const float base_text_h = tb1 ? tb1->bounds.h : 0.0f;

        SystemPreferences pref_rtl = {};
        pref_rtl.theme = SystemTheme::Dark;
        pref_rtl.high_contrast = true;
        pref_rtl.text_scale = 1.5f;
        std::snprintf(pref_rtl.locale, sizeof(pref_rtl.locale), "ar-SA");
        set_system_preferences_override(ctx, &pref_rtl);
        check(theme(ctx).id == ThemeId::HighContrast &&
              active_text_scale(ctx) > 1.49f && active_text_scale(ctx) < 1.51f &&
              active_layout_direction(ctx) == LayoutDirection::Rtl, __LINE__);

        run_e03_frame();
        const A11yNode* ra = find_a11y_node(rtl_a, ctx);
        const A11yNode* rb = find_a11y_node(rtl_b, ctx);
        const A11yNode* tb2 = find_a11y_node(txt_box, ctx);
        check(ra && rb && tb2 && ra->bounds.x > rb->bounds.x && tb2->bounds.h > base_text_h * 1.25f, __LINE__);

        apply_system_preferences(ctx, false, false, false);
        set_system_preferences_override(ctx, nullptr);
        set_theme(Theme::dark(), ctx);
        check(active_text_scale(ctx) == 1.0f && active_layout_direction(ctx) == LayoutDirection::Ltr, __LINE__);
    }

    // A11yAction::ScrollUp / ScrollDown on scroll container and virtual list.
    {
        const uint32_t sc_id = id("a11y_c03_scroll");
        const uint32_t vl_id = id("a11y_c03_vlist");
        VirtualListSlice vl_slice = {};
        const auto run_c03_frame = [&]() noexcept {
            begin_frame(ctx, {.viewport_w = 640, .viewport_h = 480});
            begin_box({.id = id("a11y_c03_root"), .axis = Axis::Row, .width = Sizing::fixed(640), .height = Sizing::fixed(480), .gap = 12});
            begin_box({.id = sc_id, .axis = Axis::Col, .width = Sizing::fixed(160), .height = Sizing::fixed(80), .clip_children = true, .scroll_y = true});
            for (uint32_t i = 0; i < 10u; ++i) {
                box({.width = Sizing::fixed(120), .height = Sizing::fixed(40)});
            }
            end_box();
            vl_slice = begin_virtual_list({.id = vl_id, .item_count = 40u, .item_height_px = 24.0f, .width = Sizing::fixed(160), .height = Sizing::fixed(80)});
            for (uint32_t i = vl_slice.first_index; i < vl_slice.end_index; ++i) {
                box({.width = Sizing::fixed(120), .height = Sizing::fixed(24)});
            }
            end_virtual_list();
            end_box();
            end_frame(ctx);
        };

        constexpr uint32_t kScrollBits =
            a11y_action_bit(A11yAction::ScrollUp) | a11y_action_bit(A11yAction::ScrollDown);
        run_c03_frame();
        const A11yNode* scn = find_a11y_node(sc_id, ctx);
        const A11yNode* vln = find_a11y_node(vl_id, ctx);
        check(scn && (scn->actions_mask & kScrollBits) == kScrollBits, __LINE__);
        check(vln && (vln->actions_mask & kScrollBits) == kScrollBits, __LINE__);

        check(perform_a11y_action(sc_id, A11yAction::ScrollDown, 0.0f, {}, ctx), __LINE__);
        check(perform_a11y_action(vl_id, A11yAction::ScrollDown, 0.0f, {}, ctx), __LINE__);
        run_c03_frame();
        const float sc_down_y = scroll_offset(sc_id).y;
        const double vl_down_y = virtual_list_scroll_offset(vl_id);
        check(sc_down_y >= 40.0f && vl_down_y >= 40.0 && vl_slice.scroll_y >= 40.0, __LINE__);

        check(perform_a11y_action(sc_id, A11yAction::ScrollUp, 0.0f, {}, ctx), __LINE__);
        check(perform_a11y_action(vl_id, A11yAction::ScrollUp, 0.0f, {}, ctx), __LINE__);
        run_c03_frame();
        check(scroll_offset(sc_id).y == 0.0f && virtual_list_scroll_offset(vl_id) == 0.0 && vl_slice.scroll_y == 0.0, __LINE__);
    }

    // pointer_gesture_phase lifecycle and multi-touch active_touch_points.
    {
        begin_frame(ctx, {.viewport_w = 640, .viewport_h = 480, .dpi_scale = 1.0f});
        end_frame(ctx);

        SDL_Event pb = {}; pb.type = SDL_EVENT_PINCH_BEGIN; process_event(ctx, pb);
        check(pointer_gesture_phase(ctx) == PointerGesturePhase::Begin, __LINE__);
        SDL_Event pu = {}; pu.type = SDL_EVENT_PINCH_UPDATE; pu.pinch.scale = 1.15f; process_event(ctx, pu);
        check(pointer_gesture_phase(ctx) == PointerGesturePhase::Update, __LINE__);
        SDL_Event pe = {}; pe.type = SDL_EVENT_PINCH_END; process_event(ctx, pe);
        check(pointer_gesture_phase(ctx) == PointerGesturePhase::End, __LINE__);
        begin_frame(ctx, {.viewport_w = 640, .viewport_h = 480}); end_frame(ctx);
        check(pointer_gesture_phase(ctx) == PointerGesturePhase::None, __LINE__);

        SDL_Event tf1 = {}; tf1.type = SDL_EVENT_FINGER_DOWN; tf1.tfinger.fingerID = 201u; tf1.tfinger.x = 0.25f; tf1.tfinger.y = 0.5f; tf1.tfinger.pressure = 0.75f;
        SDL_Event tf2 = {}; tf2.type = SDL_EVENT_FINGER_DOWN; tf2.tfinger.fingerID = 202u; tf2.tfinger.x = 0.75f; tf2.tfinger.y = 0.25f; tf2.tfinger.pressure = 0.4f;
        process_event(ctx, tf1);
        process_event(ctx, tf2);
        TouchPoint pts[4] = {};
        const uint32_t tp_cnt = active_touch_points(pts, 4u, ctx);
        check(tp_cnt == 2u && active_touch_points(nullptr, 0u, ctx) == 2u, __LINE__);
        check(pts[0].finger_id == 201u && pts[0].pos.x > 159.5f && pts[0].pos.x < 160.5f &&
              pts[0].pos.y > 239.5f && pts[0].pos.y < 240.5f && pts[0].pressure > 0.74f && pts[0].pressure < 0.76f, __LINE__);
        check(pts[1].finger_id == 202u && pts[1].pos.x > 479.5f && pts[1].pos.x < 480.5f &&
              pts[1].pos.y > 119.5f && pts[1].pos.y < 120.5f && pts[1].pressure > 0.39f && pts[1].pressure < 0.41f, __LINE__);

        SDL_Event tf2m = {}; tf2m.type = SDL_EVENT_FINGER_MOTION; tf2m.tfinger.fingerID = 202u; tf2m.tfinger.x = 0.5f; tf2m.tfinger.y = 0.75f; tf2m.tfinger.pressure = 0.6f;
        process_event(ctx, tf2m);
        check(active_touch_points(pts, 4u, ctx) == 2u && pts[1].pos.x > 319.5f && pts[1].pos.x < 320.5f &&
              pts[1].pos.y > 359.5f && pts[1].pos.y < 360.5f && pts[1].pressure > 0.59f && pts[1].pressure < 0.61f, __LINE__);

        SDL_Event tf1c = {}; tf1c.type = SDL_EVENT_FINGER_CANCELED; tf1c.tfinger.fingerID = 201u;
        process_event(ctx, tf1c);
        check(pointer_gesture_phase(ctx) == PointerGesturePhase::Cancel && active_touch_points(pts, 4u, ctx) == 1u && pts[0].finger_id == 202u, __LINE__);
        begin_frame(ctx, {.viewport_w = 640, .viewport_h = 480}); end_frame(ctx);
        check(pointer_gesture_phase(ctx) == PointerGesturePhase::None, __LINE__);

        SDL_Event flost = {}; flost.type = SDL_EVENT_WINDOW_FOCUS_LOST;
        process_event(ctx, flost);
        check(pointer_gesture_phase(ctx) == PointerGesturePhase::Cancel && active_touch_points(nullptr, 0u, ctx) == 0u, __LINE__);
        begin_frame(ctx, {.viewport_w = 640, .viewport_h = 480}); end_frame(ctx);
        check(pointer_gesture_phase(ctx) == PointerGesturePhase::None, __LINE__);
    }

    // Multi-MIME clipboard roundtrip (text/html, text/plain, custom binary payload).
    {
        static constexpr const char kHtml[] = "<b>Etch</b>";
        static constexpr const char kPlain[] = "Etch";
        static constexpr uint8_t kCustom[] = {0x45u, 0x00u, 0x74u, 0xFFu, 0x10u};
        const MimeDragEntry entries[] = {
            {.mime_type = str_lit("text/html"), .bytes = reinterpret_cast<const uint8_t*>(kHtml), .size = static_cast<uint32_t>(sizeof(kHtml) - 1u)},
            {.mime_type = str_lit("text/plain"), .bytes = reinterpret_cast<const uint8_t*>(kPlain), .size = static_cast<uint32_t>(sizeof(kPlain) - 1u)},
            {.mime_type = str_lit("application/x-etch-node"), .bytes = kCustom, .size = static_cast<uint32_t>(sizeof(kCustom))},
        };
        check(set_clipboard_mime(entries), __LINE__);
        check(has_clipboard_mime(str_lit("text/html")) &&
              has_clipboard_mime(str_lit("text/plain")) &&
              has_clipboard_mime(str_lit("application/x-etch-node")) &&
              !has_clipboard_mime(str_lit("image/png")), __LINE__);

        begin_frame(ctx, {.viewport_w = 640, .viewport_h = 480});
        const ClipboardMimeData got_html = get_clipboard_mime(str_lit("text/html"));
        const ClipboardMimeData got_plain = get_clipboard_mime(str_lit("text/plain"));
        const ClipboardMimeData got_custom = get_clipboard_mime(str_lit("application/x-etch-node"));
        const ClipboardMimeData got_missing = get_clipboard_mime(str_lit("image/png"));
        check(got_html.bytes && got_html.size_bytes == sizeof(kHtml) - 1u &&
              std::memcmp(got_html.bytes, kHtml, sizeof(kHtml) - 1u) == 0, __LINE__);
        check(got_plain.bytes && got_plain.size_bytes == sizeof(kPlain) - 1u &&
              std::memcmp(got_plain.bytes, kPlain, sizeof(kPlain) - 1u) == 0, __LINE__);
        check(got_custom.bytes && got_custom.size_bytes == sizeof(kCustom) &&
              std::memcmp(got_custom.bytes, kCustom, sizeof(kCustom)) == 0, __LINE__);
        check(!got_missing.bytes && got_missing.size_bytes == 0u, __LINE__);
        end_frame(ctx);

        Arena custom_arena = arena_create(256u);
        const ClipboardMimeData arena_copy = get_clipboard_mime(str_lit("application/x-etch-node"), &custom_arena);
        check(arena_copy.bytes && arena_copy.size_bytes == sizeof(kCustom) &&
              std::memcmp(arena_copy.bytes, kCustom, sizeof(kCustom)) == 0, __LINE__);
        arena_destroy(&custom_arena);

        check(set_clipboard_mime({}), __LINE__);
        check(!has_clipboard_mime(str_lit("text/html")) && !has_clipboard_mime(str_lit("text/plain")) &&
              !has_clipboard_mime(str_lit("application/x-etch-node")), __LINE__);
    }

    // Audit regression (Finding 14): an A11y action accepted by perform_a11y_action (return true)
    // MUST NEVER be silently discarded at end_frame when unconsumed retries are re-inserted!
    {
        const uint32_t retry_btn = id("w4b_a11y_retry_btn");
        uint32_t retry_hits = 0u;
        auto draw_retry_btn = [&]() noexcept {
            begin_box({.width = Sizing::fixed(200), .height = Sizing::fixed(60)});
            if (button({.id = retry_btn, .label = str_lit("RetryBtn")})) ++retry_hits;
            end_box();
        };
        begin_frame(ctx, {.viewport_w = 320, .viewport_h = 120});
        draw_retry_btn();
        end_frame(ctx);
        // Enqueue 2 Press actions before frame 1: frame 1 consumes #1 and keeps #2 as a retry.
        check(perform_a11y_action(retry_btn, A11yAction::Press, 0.0f, {}, ctx), __LINE__);
        check(perform_a11y_action(retry_btn, A11yAction::Press, 0.0f, {}, ctx), __LINE__);
        begin_frame(ctx, {.viewport_w = 320, .viewport_h = 120});
        draw_retry_btn();
        check(retry_hits == 1u, __LINE__);
        // While STILL inside the frame (1 unconsumed retry in flight), attempt to enqueue 20 more actions.
        uint32_t accepted_extra = 0u;
        for (uint32_t i = 0u; i < 20u; ++i) {
            if (perform_a11y_action(retry_btn, A11yAction::Press, 0.0f, {}, ctx)) {
                ++accepted_extra;
            }
        }
        check(accepted_extra == 15u, __LINE__);
        end_frame(ctx);
        for (uint32_t f = 0u; f < 16u; ++f) {
            begin_frame(ctx, {.viewport_w = 320, .viewport_h = 120});
            draw_retry_btn();
            end_frame(ctx);
        }
        check(retry_hits == 2u + accepted_extra, __LINE__);
    }

    // R3-08: a11y nodes emitted for rich text spans resolve their screen bounds from span hitboxes.
    {
        const uint32_t sp_id = id("r3_inline_link_span");
        const TextSpan spans[2] = {
            {.text = str_lit("See "), .color = Color::rgb_hex(0x111111)},
            {.text = str_lit("OpenDocs"), .color = Color::rgb_hex(0x2563EB), .underline = true, .id = sp_id},
        };
        RichTextDesc rtd{};
        rtd.id = id("r3_inline_para");
        rtd.font_size_px = 14.0f;
        begin_frame(ctx, {.viewport_w = 400, .viewport_h = 160});
        begin_box({.width = Sizing::fixed(360), .height = Sizing::fixed(100), .padding = Padding::all(12)});
        text_spans(spans, rtd);
        emit_a11y_node(sp_id, A11yRole::Link, str_lit("OpenDocs"), str_lit("https://example.com"),
                       A11yState_None, a11y_action_bit(A11yAction::Press), 0.0f, {});
        end_box();
        end_frame(ctx);
        const A11yNode* lnk = find_a11y_node(sp_id, ctx);
        check(lnk && lnk->role == A11yRole::Link && lnk->bounds.w > 20.0f && lnk->bounds.h > 10.0f && lnk->bounds.x > 0.0f, __LINE__);
        // A link split across style runs contributes one Tab stop, not one per glyph run.
        const TextSpan runs[] = {{.text = str_lit("Open"), .id = sp_id}, {.text = str_lit("Docs"), .id = sp_id}};
        const uint32_t next_id = id("after.inline.link");
        const auto link_frame = [&](uint32_t key) {
            begin_frame(ctx, {.viewport_w = 400, .viewport_h = 160, .key_pressed_code = key});
            text_spans(runs, rtd);
            emit_a11y_node(sp_id, A11yRole::Link, str_lit("OpenDocs"), {}, A11yState_None,
                           a11y_action_bit(A11yAction::Press) | a11y_action_bit(A11yAction::Focus), 0, {});
            button({.id = next_id, .label = str_lit("Next")});
            end_frame(ctx);
        };
        request_focus(0);
        link_frame(0); link_frame(SDLK_TAB); check(focused(sp_id), __LINE__);
        link_frame(SDLK_TAB); check(focused(next_id), __LINE__);
        // Verify cached_subtree hit frame preserves span_hitbox_bloom, element_bounds, and cached a11y bounds!
        const uint32_t sub_id = id("r3_cached_span_sub");
        const uint32_t csp_id = id("r3_cached_link_span");
        const TextSpan cspans[2] = {
            {.text = str_lit("Go "), .color = Color::rgb_hex(0x111111)},
            {.text = str_lit("CachedLink"), .color = Color::rgb_hex(0x2563EB), .underline = true, .id = csp_id},
        };
        const auto cached_button = id("cached.after.link");
        auto draw_cached = [&](uint32_t key = 0u) {
            begin_frame(ctx, {.viewport_w = 400, .viewport_h = 160, .pointer_pos = {-1, -1}, .key_pressed_code = key});
            begin_box({.width = Sizing::fixed(360), .height = Sizing::fixed(100), .padding = Padding::all(12)});
            if (begin_cached_subtree(sub_id, 0xCAFEBABE1234ull)) {
                RichTextDesc crtd{}; crtd.id = id("r3_cached_para"); crtd.font_size_px = 14.0f;
                text_spans(cspans, crtd);
                emit_a11y_node(csp_id, A11yRole::Link, str_lit("CachedLink"), str_lit("https://example.com/c"),
                               A11yState_None, a11y_action_bit(A11yAction::Press) | a11y_action_bit(A11yAction::Focus), 0.0f, {});
                button({.id = cached_button, .label = str_lit("Cached button")});
                end_cached_subtree();
            }
            end_box();
            end_frame(ctx);
        };
        request_focus(0u);
        draw_cached(); // capture frame
        draw_cached(); // cached hit frame
        const Rect cb = element_bounds(csp_id);
        const A11yNode* clnk = find_a11y_node(csp_id, ctx);
        check(cb.w > 20.0f && cb.h > 10.0f && clnk && clnk->bounds.w > 20.0f && clnk->bounds.h > 10.0f, __LINE__);
        check(frame_stats(ctx).cached_subtree_hits == 1u, __LINE__);
        draw_cached(SDLK_TAB); check(focused(csp_id), __LINE__);
        draw_cached(SDLK_TAB); check(focused(cached_button), __LINE__);
    }
    for (const bool high_first : {false, true}) {
        for (uint32_t frame = 0; frame < 3; ++frame) {
            begin_frame(ctx, {.viewport_w = 400, .viewport_h = 160, .key_pressed_code = frame == 2 ? uint32_t(SDLK_ESCAPE) : 0u});
            for (bool high : {high_first, !high_first}) {
                const uint32_t layer_id = id(high ? "top.popover" : "low.popover");
                const int16_t z = high ? 800 : 400;
                box({.id = layer_id, .width = Sizing::fixed(90), .height = Sizing::fixed(60), .attach_to = AttachTo::Root, .z_index = z});
                check(should_close_popover(layer_id) == (high && frame == 2), __LINE__);
                if (frame < 2) register_overlay(layer_id, z);
            }
            end_frame(ctx);
        }
    }

    // R3-01: register_overlay prevents begin_modal from stealing Escape when an inner overlay is open.
    {
        bool modal_open = true;
        bool pop_open = true;
        const uint32_t ov_mid = id("r3_modal_ov");
        const uint32_t ov_pid = id("r3_inner_ov");
        auto draw_ov = [&]() {
            if (begin_modal({.id = ov_mid, .open = &modal_open, .title = str_lit("M"), .width_px = 300})) {
                if (pop_open && consume_key_pressed(SDLK_ESCAPE, false)) pop_open = false;
                if (pop_open) {
                    register_overlay(ov_pid, 240, true);
                    begin_box({.id = ov_pid, .width = Sizing::fixed(160), .height = Sizing::fixed(120),
                               .attach_to = AttachTo::Root, .z_index = 240});
                    end_box();
                }
                end_modal();
            }
        };
        begin_frame(ctx, {.viewport_w = 480, .viewport_h = 320});
        draw_ov();
        end_frame(ctx);
        begin_frame(ctx, {.viewport_w = 480, .viewport_h = 320, .key_pressed_code = SDLK_ESCAPE});
        draw_ov();
        end_frame(ctx);
        check(modal_open && !pop_open, __LINE__);
        begin_frame(ctx, {.viewport_w = 480, .viewport_h = 320, .key_pressed_code = SDLK_ESCAPE});
        draw_ov();
        end_frame(ctx);
        check(!modal_open, __LINE__);
        // Verify int16_t z_index saturation at extreme z=32760 never wraps negative.
        bool hi_open = true;
        const uint32_t hi_mid = id("r3_hi_z_modal");
        begin_frame(ctx, {.viewport_w = 480, .viewport_h = 320});
        if (begin_modal({.id = hi_mid, .open = &hi_open, .title = str_lit("HiZ"), .width_px = 260, .z_index = 32760})) {
            end_modal();
        }
        end_frame(ctx);
        check(hi_open && element_bounds(hi_mid).w > 100.0f, __LINE__);
    }

    free_text_buffer(&document);destroy_context(ctx);set_current_context(restore);return ok;
}
