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
void wideText(lv_obj_t* o,const string& where,string& bad){
    if(lv_obj_is_hidden(o))return;
    for(uint32_t i=0;i<lv_obj_get_child_count(o);i++)wideText(lv_obj_get_child(o,int(i)),where,bad);
    if(!lv_obj_has_flag(o,LV_OBJ_FLAG_CLICKABLE)||lv_obj_get_child_count(o)!=1)return;
    auto l=lv_obj_get_child(o,0);
    if(lv_obj_check_type(l,&lv_label_class)&&lv_label_get_long_mode(l)!=LV_LABEL_LONG_MODE_DOTS&&lv_obj_get_width(l)>lv_obj_get_width(o)-6)
        bad+=where+" button: "+lv_label_get_text(l)+"\n";
}
