// 自訂裝置名稱。只存在本機，不寫入 BMC。關閉視窗由主迴圈處理。
string cleanName(const string& text){
    string s;
    for(char c:text)s+=(unsigned char)c<32||c==127?' ':c;
    auto from=s.find_first_not_of(' ');
    return from==string::npos?"":s.substr(from,s.find_last_not_of(' ')-from+1);
}
namespace renameDialog {
lv_obj_t *shade=nullptr,*field,*cancelButton,*saveButton;
enum Choice { Waiting, Cancel, Save };
Choice choice=Waiting;
string text;
void open(const string& reported,const string& current){
    if(shade)return;
    choice=Waiting;text.clear();
    shade=box(lv_layer_top(),0,0,lv_pct(100),lv_pct(100),0,0);
    lv_obj_set_style_bg_color(shade,lv_color_hex(0x030915),0);
    lv_obj_set_style_bg_opa(shade,LV_OPA_70,0);
    lv_obj_set_clickable(shade,true);
    auto card=box(shade,0,0,620,290,panel,16);
    lv_obj_center(card);
    lv_obj_set_style_border_color(card,lv_color_hex(prefs::color(0x36546c)),0);
    lv_obj_set_style_border_width(card,1,0);
    label(card,36,28,"Rename device",teal,20);
    field=lv_textarea_create(card);
    lv_textarea_set_one_line(field,true);
    lv_textarea_set_max_length(field,40);
    lv_obj_set_pos(field,36,74);lv_obj_set_size(field,548,48);
    lv_obj_set_style_text_font(field,lang10::font(14),0);
    lv_obj_set_style_bg_color(field,lv_color_hex(prefs::color(0x0a1525)),0);
    lv_obj_set_style_text_color(field,lv_color_hex(prefs::color(ink)),0);
    lv_obj_set_style_text_color(field,lv_color_hex(prefs::color(muted)),LV_PART_TEXTAREA_PLACEHOLDER);
    lv_obj_set_style_border_color(field,lv_color_hex(prefs::color(teal)),0);
    lv_textarea_set_placeholder_text(field,reported.c_str());
    lv_textarea_set_text(field,current.c_str());
    lv_obj_add_state(field,LV_STATE_FOCUSED);
    auto hint=label(card,36,136,"Stored on this computer only. Leave blank to use the name reported by the BMC.",muted);
    lv_obj_set_width(hint,548);
    box(card,36,200,548,1,0x36546c,0);
    cancelButton=lv_obj_get_parent(button(card,300,224,134,"Cancel",[](lv_event_t*){choice=Cancel;}));
    saveButton=lv_obj_get_parent(button(card,450,224,134,"Save",[](lv_event_t*){choice=Save;},true));
}
void key(const SDL_Event& ev){
    if(ev.type==SDL_KEYDOWN){
        auto k=ev.key.keysym.sym;
        bool ctrl=ev.key.keysym.mod&KMOD_CTRL;
        if(k==SDLK_ESCAPE){choice=Cancel;return;}
        if(ctrl&&k==SDLK_a){lv_textarea_set_text(field,"");return;}
        if(ctrl&&k==SDLK_v){
            if(auto p=SDL_GetClipboardText()){lv_textarea_add_text(field,cleanName(p).c_str());SDL_free(p);}
            return;
        }
    }
    if(loginKey(field,ev))choice=Save;
}
Choice poll(){
    auto result=choice;
    if(shade&&result!=Waiting){
        text=cleanName(lv_textarea_get_text(field));
        lv_obj_delete(shade);
        shade=field=cancelButton=saveButton=nullptr;
        choice=Waiting;
    }
    return result;
}
}
