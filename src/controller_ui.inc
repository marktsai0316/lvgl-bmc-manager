// 控制器總覽面板。主機電源與指示燈隨取樣更新，其餘取自上次登入時讀到的 Manager 與主機資源。
// 尚未讀取的欄位提示重新登入，裝置未提供的顯示「-」。
lv_obj_t* statusTile(lv_obj_t* parent,int x,const char* title,const string& value,int tint,const char* icon){
    auto tile=box(parent,x,56,154,56,0x0a1525,10);
    label(tile,14,6,title,muted);
    auto text=label(tile,14,27,value,tint,20);
    lv_obj_update_layout(text);
    if(lv_obj_get_width(text)>100){ // 裝置回報的內容過長時縮小字型並省略
        lv_obj_set_style_text_font(text,lang10::font(14),0);
        lv_label_set_long_mode(text,LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_size(text,98,22);
    }
    if(icon)lv_obj_align(label(tile,0,0,string(icon),tint,20),LV_ALIGN_RIGHT_MID,-14,0);
    return tile;
}
// 沒有讀到狀態時的說明：尚未登入，或登入後裝置仍未提供。
string absent(bool live){return live?"-":tr("Sign in first");}
// 亮起為實心，閃爍加外圈，其餘為空心。
void ledTile(lv_obj_t* parent,int x,const string& led,bool live){
    bool on=led=="Lit"||led=="Blinking";
    int tint=led.empty()&&!live?0xffc467:led.empty()||!live?muted:on?0x5aa9ff:ink;
    auto lamp=box(statusTile(parent,x,"Indicator LED",led.empty()?absent(live):tr(led),tint,nullptr),0,0,14,14,tint,7);
    lv_obj_align(lamp,LV_ALIGN_RIGHT_MID,-17,0);
    auto shade=lv_color_hex(prefs::color(tint));
    if(!on){
        lv_obj_set_style_bg_opa(lamp,LV_OPA_TRANSP,0);
        lv_obj_set_style_border_color(lamp,shade,0);lv_obj_set_style_border_width(lamp,2,0);
    }else if(led=="Blinking"){
        lv_obj_set_style_outline_color(lamp,shade,0);
        lv_obj_set_style_outline_width(lamp,2,0);lv_obj_set_style_outline_pad(lamp,3,0);
    }
}
struct Field { const char* title; string value; bool read=true; };
int fieldGroup(lv_obj_t* parent,int y,const string& title,const vector<Field>& fields){
    auto head=label(parent,28,y,title,teal);
    lv_obj_update_layout(head);
    int from=28+lv_obj_get_width(head)+12;
    box(parent,from,y+9,512-from,1,0x203851,0);
    y+=22;
    for(auto& f:fields){
        label(parent,28,y,f.title,muted);
        auto value=label(parent,160,y,!f.read?tr("Sign in again to read"):f.value.empty()?string("-"):f.value,
            !f.read?0xffc467:f.value.empty()?muted:ink);
        lv_label_set_long_mode(value,LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_size(value,352,22);
        y+=22;
    }
    return y;
}
// power 為 On、Off 或空白。live 表示目前仍持續讀取，否則電源與指示燈以灰色顯示最後讀到的狀態。
void controllerRows(lv_obj_t* parent,const Device* d,const string& power,bool live){
    lv_obj_clean(parent);
    label(parent,28,24,"Controller overview",teal,20);
    if(!d){
        auto badge=box(parent,238,150,64,64,0x203851,16);
        lv_obj_center(label(badge,0,0,string(LV_SYMBOL_EYE_CLOSE),teal,28));
        lv_obj_align(label(parent,0,0,"Not managed yet",ink,20),LV_ALIGN_TOP_MID,0,234);
        auto hint=label(parent,28,270,"Sign in to read the controller details.",muted);
        lv_obj_set_width(hint,484);
        lv_obj_set_style_text_align(hint,LV_TEXT_ALIGN_CENTER,0);
        return;
    }
    lv_obj_align(label(parent,0,0,live?"Power and LED update live":"Last successful read",muted),LV_ALIGN_TOP_RIGHT,-28,29);
    string health=d->health=="OK"?"Normal":d->health=="Warning"||d->health=="Critical"?d->health:"Unknown";
    statusTile(parent,28,"Health",tr(health),hue(health=="Normal"?"OK":health),
        health=="Normal"?LV_SYMBOL_OK:health=="Unknown"?LV_SYMBOL_MINUS:LV_SYMBOL_WARNING);
    bool known=!power.empty();
    statusTile(parent,193,"Host power",known?tr(power):absent(live),!known&&!live?0xffc467:!known||!live?muted:power=="On"?teal:ink,
        LV_SYMBOL_POWER);
    ledTile(parent,358,d->led,live);
    int y=fieldGroup(parent,122,"BMC",{{"Manager type",d->manager.type},{"Manager name",d->manager.name},
        {"Model",d->model},{"Firmware",d->firmware},{"Manager UUID",d->manager.uuid},{"BMC MAC",d->manager.mac,d->macRead}});
    fieldGroup(parent,y+6,tr("Host system"),{{"Manufacturer",d->host.manufacturer,d->hostRead},
        {"System model",d->host.model,d->hostRead},{"BIOS version",d->host.bios,d->biosRead},
        {"System UUID",d->host.uuid,d->hostRead}});
}
