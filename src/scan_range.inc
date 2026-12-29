// 探索頁的掃描範圍。按 Enter 或「探索」才會套用，輸入途中不影響目前的掃描。
lv_obj_t *rangeTools,*rangeInput;
bool typingRange=false,rangeBad=false;
string rangeError; // 欄位內容改變後即移除，不覆蓋掃描狀態
void paintRange(){
    lv_obj_set_style_border_color(rangeInput,lv_color_hex(prefs::color(rangeBad?0xff818a:typingRange?teal:0x36546c)),0);
}
void clearRangeError(){
    if(rangeBad)update112=true;
    rangeBad=false;paintRange();
}
void resetRange(){
    typingRange=false;
    lv_textarea_set_text(rangeInput,lab11()?"":rangeName.c_str());
    clearRangeError();
}
void applyRange(){
    if(!canRange11()){discovery11();return;}
    auto error=scan11(lv_textarea_get_text(rangeInput));
    if(error.empty()){resetRange();return;}
    rangeError=error;rangeBad=true;render();
}
void rangeKey(const SDL_Event& e){
    if(!typingRange||!canRange11())return;
    editKey(rangeInput,e);
    if(e.type!=SDL_KEYDOWN)return;
    switch(e.key.keysym.sym){
        case SDLK_RETURN:case SDLK_KP_ENTER:if(!e.key.repeat)applyRange();break;
        case SDLK_ESCAPE:resetRange();break;
        case SDLK_a:if(e.key.keysym.mod&KMOD_CTRL){lv_textarea_set_text(rangeInput,"");clearRangeError();}break;
    }
}
void rangeCreate(){
    rangeTools=box(area,560,8,238,68,0x0a1525,0);
    label(rangeTools,2,2,"Scan range",muted);
    rangeInput=rangeText(rangeTools,0,27,238);
    style112(rangeInput);
    // 模擬器固定使用本機測試端點，不能改掃實體網段。
    lv_textarea_set_placeholder_text(rangeInput,lab11()?tr("Loopback lab").c_str():"192.0.2.0/24");
    if(!canRange11())lv_obj_add_state(rangeInput,LV_STATE_DISABLED);
    lv_obj_add_event_cb(rangeInput,[](lv_event_t*){typingRange=canRange11();paintRange();},LV_EVENT_CLICKED,nullptr);
    lv_obj_add_event_cb(rangeInput,[](lv_event_t*){clearRangeError();},LV_EVENT_VALUE_CHANGED,nullptr);
    resetRange();
}
