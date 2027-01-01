// 測試用。找出畫面上有翻譯卻仍顯示英文原文的文字，以空白或斜線分段比對。
void rawText(lv_obj_t* o,const string& where,string& bad){
    if(lv_obj_is_hidden(o))return;
    if(lv_obj_check_type(o,&lv_label_class)){
        string text=lv_label_get_text(o);
        if(SDL_getenv("BMC_TEXTS")&&where.rfind("zh-TW",0)==0&&regex_search(text,regex("[A-Za-z]{3}")))
            ofstream(SDL_getenv("BMC_TEXTS"),ios::app)<<where<<"  |  "<<text<<"\n";
        if(lang10::code=="en-US")return;
        static const regex gap("   +|  /  | / |\\n");
        for(sregex_token_iterator at(text.begin(),text.end(),gap,-1),end;at!=end;++at){
            auto part=at->str();
            auto known=lang10::words.find(part);
            if(part!="OK"&&known!=lang10::words.end()&&known->second!=part)bad+=where+" untranslated: "+part+"\n";
        }
        return;
    }
    for(uint32_t i=0;i<lv_obj_get_child_count(o);i++)rawText(lv_obj_get_child(o,int(i)),where,bad);
}
// 按鈕文字不能超出按鈕。
// 裝置詳情的按鈕、輸入欄與名稱不可重疊，也不可超出左右邊界。
bool crowded(lv_obj_t* page){
    lv_obj_update_layout(page);
    vector<lv_area_t> used;
    for(uint32_t i=0;i<lv_obj_get_child_count(page);i++){
        auto o=lv_obj_get_child(page,int(i));
        const bool field=lv_obj_check_type(o,&lv_textarea_class)||lv_obj_check_type(o,&lv_switch_class)||lv_obj_check_type(o,&lv_label_class);
        if(lv_obj_is_hidden(o)||(!field&&(!lv_obj_has_flag(o,LV_OBJ_FLAG_CLICKABLE)||lv_obj_get_height(o)>50)))continue;
        lv_area_t a;lv_obj_get_coords(o,&a);
        if(a.x2<a.x1||a.y2<a.y1)continue; // 空白文字
        if(a.x1<60||a.x2>=1220)return true;
        for(auto& b:used)if(a.x1<=b.x2&&b.x1<=a.x2&&a.y1<=b.y2&&b.y1<=a.y2)return true;
        used.push_back(a);
    }
    return used.size()<8;
}
// 畫面上是否有這段文字。
bool shows(lv_obj_t* o,const string& text){
    if(lv_obj_check_type(o,&lv_label_class)&&text==lv_label_get_text(o))return true;
    for(uint32_t i=0;i<lv_obj_get_child_count(o);i++)if(shows(lv_obj_get_child(o,int(i)),text))return true;
    return false;
}
void wideText(lv_obj_t* o,const string& where,string& bad){
    if(lv_obj_is_hidden(o))return;
    for(uint32_t i=0;i<lv_obj_get_child_count(o);i++)wideText(lv_obj_get_child(o,int(i)),where,bad);
    if(!lv_obj_has_flag(o,LV_OBJ_FLAG_CLICKABLE)||lv_obj_get_child_count(o)!=1)return;
    auto l=lv_obj_get_child(o,0);
    if(lv_obj_check_type(l,&lv_label_class)&&lv_label_get_long_mode(l)!=LV_LABEL_LONG_MODE_DOTS&&lv_obj_get_width(l)>lv_obj_get_width(o)-6)
        bad+=where+" button: "+lv_label_get_text(l)+"\n";
}
