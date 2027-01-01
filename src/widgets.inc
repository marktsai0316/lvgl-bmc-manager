constexpr int ink=0xe8f1fb, muted=0x99adc5, teal=0x46e0bf, panel=0x132338;
// 主機電源的顏色，各頁一致。關閉使用橘黃色，未知或轉換中為灰色。
int powerTint(const std::string& state){return state=="On"?teal:state=="Off"?0xffc467:muted;}

lv_obj_t* box(lv_obj_t* p,int x,int y,int w,int h,int bg,int radius=10){
    auto o=lv_obj_create(p);
    lv_obj_remove_style_all(o);
    lv_obj_set_pos(o,x,y);
    lv_obj_set_size(o,w,h);
    lv_obj_set_style_radius(o,radius,0);
    lv_obj_set_style_bg_color(o,lv_color_hex(prefs::color(bg)),0);
    lv_obj_set_style_bg_opa(o,LV_OPA_COVER,0);
    lv_obj_set_scrollable(o,false);
    return o;
}
lv_obj_t* label(lv_obj_t* p,int x,int y,string s,int color=ink,int size=14){
    auto o=lv_label_create(p);
    lv_obj_set_style_text_font(o,lang10::font(size),0);
    lv_obj_set_style_text_color(o,lv_color_hex(prefs::color(color)),0);
    lv_label_set_text(o,s.c_str());
    lv_obj_set_pos(o,x,y);
    return o;
}
lv_obj_t* label(lv_obj_t* p,int x,int y,const char* s,int color=ink,int size=14){
    return label(p,x,y,tr(s),color,size);
}
lv_obj_t* button(lv_obj_t* p,int x,int y,int width,string title,lv_event_cb_t cb,bool primary=false,bool translate=true){
    auto o=box(p,x,y,width,40,primary?teal:0x203851,8);
    lv_obj_set_clickable(o,true);
    lv_obj_set_style_bg_color(o,lv_color_hex(0x3b8a93),LV_STATE_PRESSED);
    lv_obj_add_event_cb(o,cb,LV_EVENT_CLICKED,nullptr);
    auto t=label(o,0,0,translate?tr(title):title,primary?0x071922:ink);
    lv_obj_center(t);
    return t;
}

lv_obj_t* toggleSwitch(lv_obj_t* parent,int x,int y,bool allowed,bool checked){
    auto sw=lv_switch_create(parent);
    lv_obj_set_pos(sw,x,y);
    if(checked)lv_obj_add_state(sw,LV_STATE_CHECKED);
    lv_obj_set_size(sw,56,28);
    lv_obj_set_style_bg_color(sw,lv_color_hex(prefs::color(0x456581)),0);
    lv_obj_set_style_bg_color(sw,lv_color_hex(prefs::color(teal)),LV_PART_INDICATOR|LV_STATE_CHECKED);
    if(!allowed)lv_obj_add_state(sw,LV_STATE_DISABLED);
    return sw;
}

lv_obj_t* passwordSwitch(lv_obj_t* parent,int x,int y,bool allowed){
    auto caption=label(parent,x,y+11,"Don't save password");
    auto sw=toggleSwitch(parent,x+156,y+6,allowed,false);
    lv_obj_add_event_cb(sw,[](lv_event_t* e){
        auto control=static_cast<lv_obj_t*>(lv_event_get_current_target(e));
        auto text=static_cast<lv_obj_t*>(lv_event_get_user_data(e));
        bool save=lv_obj_has_state(control,LV_STATE_CHECKED);
        lv_label_set_text(text,tr(save?"Save password":"Don't save password").c_str());
    },LV_EVENT_VALUE_CHANGED,caption);
    return sw;
}
void resetPasswordSwitch(lv_obj_t* sw){
    if(!sw)return;
    lv_obj_remove_state(sw,LV_STATE_CHECKED);
    lv_obj_send_event(sw,LV_EVENT_VALUE_CHANGED,nullptr);
}
lv_obj_t* liveSwitch(lv_obj_t* parent,bool allowed,bool live,lv_event_cb_t changed){
    label(parent,584,38,live?"Live":"Stopped",live?teal:muted);
    auto sw=toggleSwitch(parent,686,32,allowed,live);
    lv_obj_add_event_cb(sw,changed,LV_EVENT_VALUE_CHANGED,nullptr);
    return sw;
}

namespace exitDialog {
lv_obj_t *shade=nullptr,*cancelButton,*exitButton;
enum Choice { Waiting, Cancel, Exit };
Choice choice=Waiting;
void open(){
    if(shade)return;
    choice=Waiting;
    shade=box(lv_layer_top(),0,0,lv_pct(100),lv_pct(100),0,0);
    lv_obj_set_style_bg_color(shade,lv_color_hex(0x030915),0);
    lv_obj_set_style_bg_opa(shade,LV_OPA_70,0);
    lv_obj_set_clickable(shade,true);
    auto card=box(shade,0,0,520,196,panel,16);
    lv_obj_center(card);
    lv_obj_set_style_border_color(card,lv_color_hex(prefs::color(0x36546c)),0);
    lv_obj_set_style_border_width(card,1,0);
    auto badge=box(card,28,28,48,48,0x203851,12);
    lv_obj_center(label(badge,0,0,LV_SYMBOL_POWER,teal,20));
    label(card,94,26,"Exit BMC Manager?",ink,20);
    label(card,94,62,"Local monitoring will stop.",muted);
    box(card,28,104,462,1,0x36546c,0);
    cancelButton=lv_obj_get_parent(button(card,220,128,128,"Cancel",[](lv_event_t*){choice=Cancel;}));
    exitButton=lv_obj_get_parent(button(card,362,128,128,"Exit",[](lv_event_t*){choice=Exit;},true));
}
void key(const SDL_Event& ev){
    if(ev.type==SDL_KEYDOWN&&ev.key.keysym.sym==SDLK_ESCAPE)choice=Cancel;
}
Choice poll(){
    auto result=choice;
    if(shade&&result!=Waiting){
        lv_obj_delete(shade);
        shade=cancelButton=exitButton=nullptr;
        choice=Waiting;
    }
    return result;
}
}

void focusLoginField(lv_obj_t* field){
    lv_group_focus_obj(field);
    if(SDL_WasInit(SDL_INIT_VIDEO)&&!SDL_IsTextInputActive())SDL_StartTextInput();
}
void bindLoginField(lv_group_t* group,lv_obj_t* field){
    lv_group_add_obj(group,field);
    lv_obj_add_event_cb(field,[](lv_event_t* e){
        focusLoginField(static_cast<lv_obj_t*>(lv_event_get_current_target(e)));
    },LV_EVENT_PRESSED,nullptr);
}
bool loginKey(lv_obj_t* field,const SDL_Event& e,decltype(&SDL_GetClipboardText) readText=SDL_GetClipboardText){
    if(e.type==SDL_TEXTINPUT){
        lv_textarea_add_text(field,e.text.text);
        return false;
    }
    if(e.type!=SDL_KEYDOWN)return false;
    auto key=e.key.keysym.sym;
    if((e.key.keysym.mod&KMOD_CTRL)&&key==SDLK_v){
        if(!e.key.repeat&&lv_textarea_get_password_mode(field)){
            if(auto text=readText()){
                size_t n=SDL_strlen(text);
                text[strcspn(text,"\r\n")]=0;
                lv_textarea_add_text(field,text);
                volatile char* bytes=text;
                for(size_t i=0;i<n;i++)bytes[i]=0;
                SDL_free(text);
            }
        }
        return false;
    }
    switch(key){
        case SDLK_BACKSPACE:lv_textarea_delete_char(field);break;
        case SDLK_DELETE:lv_textarea_delete_char_forward(field);break;
        case SDLK_LEFT:lv_textarea_cursor_left(field);break;
        case SDLK_RIGHT:lv_textarea_cursor_right(field);break;
        case SDLK_HOME:lv_textarea_set_cursor_pos(field,0);break;
        case SDLK_END:lv_textarea_set_cursor_pos(field,LV_TEXTAREA_CURSOR_LAST);break;
        case SDLK_TAB:
            if(auto group=lv_obj_get_group(field)){
                if(e.key.keysym.mod&KMOD_SHIFT)lv_group_focus_prev(group);
                else lv_group_focus_next(group);
            }
            break;
        case SDLK_KP_ENTER:case SDLK_RETURN:return !e.key.repeat;
    }
    return false;
}
// 依實際寬度截短文字。
string fit05(string s,int width){
    lv_point_t size;
    for(size_t n=lang10::length(s);n;n--){
        auto part=lang10::clip(s,n);
        if(part!=s)part+="...";
        lv_text_get_size(&size,part.c_str(),lang10::font(14),0,0,LV_COORD_MAX,LV_TEXT_FLAG_NONE);
        if(size.x<=width)return part;
    }
    return "";
}
// 一般文字欄位的編輯按鍵。Enter、Esc 與清空由各畫面自行處理。
void editKey(lv_obj_t* field,const SDL_Event& e){
    if(e.type==SDL_TEXTINPUT)lv_textarea_add_text(field,e.text.text);
    if(e.type!=SDL_KEYDOWN)return;
    switch(e.key.keysym.sym){
        case SDLK_BACKSPACE:lv_textarea_delete_char(field);break;
        case SDLK_DELETE:lv_textarea_delete_char_forward(field);break;
        case SDLK_LEFT:lv_textarea_cursor_left(field);break;
        case SDLK_RIGHT:lv_textarea_cursor_right(field);break;
        case SDLK_v:if(e.key.keysym.mod&KMOD_CTRL){
            auto p=SDL_GetClipboardText();
            if(p){string v=p;SDL_free(p);v=v.substr(0,v.find_first_of("\r\n"));lv_textarea_add_text(field,v.c_str());}
        }break;
    }
}
// 掃描範圍欄位只收 CIDR 會用到的字元。停用時維持深色底，只將文字轉灰。
lv_obj_t* rangeText(lv_obj_t* parent,int x,int y,int width){
    auto o=lv_textarea_create(parent);
    lv_textarea_set_one_line(o,true);
    lv_textarea_set_accepted_chars(o,"0123456789./");
    lv_textarea_set_max_length(o,18);
    lv_obj_set_pos(o,x,y);lv_obj_set_size(o,width,40);
    lv_obj_set_style_pad_top(o,11,0);lv_obj_set_style_pad_bottom(o,6,0);
    lv_obj_set_scrollbar_mode(o,LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_style_text_color(o,lv_color_hex(prefs::color(muted)),LV_PART_TEXTAREA_PLACEHOLDER);
    lv_obj_set_style_text_color(o,lv_color_hex(prefs::color(muted)),LV_STATE_DISABLED);
    lv_obj_set_style_color_filter_opa(o,LV_OPA_TRANSP,LV_STATE_DISABLED);
    lv_obj_set_style_recolor_opa(o,LV_OPA_TRANSP,LV_STATE_DISABLED);
    return o;
}
