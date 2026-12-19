constexpr int ink=0xe8f1fb, muted=0x99adc5, teal=0x46e0bf, panel=0x132338;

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
