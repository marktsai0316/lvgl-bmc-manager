// 選擇指示燈狀態。關閉視窗與送出由主迴圈處理。
namespace ledDialog {
lv_obj_t *shade=nullptr,*cancelButton;
map<string,lv_obj_t*> choices;
bool closing=false;
string choice; // 空白表示取消
void open(const string& name,const string& endpoint,const string& current){
    if(shade)return;
    closing=false;choice.clear();
    shade=box(lv_layer_top(),0,0,lv_pct(100),lv_pct(100),0,0);
    lv_obj_set_style_bg_color(shade,lv_color_hex(0x030915),0);
    lv_obj_set_style_bg_opa(shade,LV_OPA_70,0);
    lv_obj_set_clickable(shade,true);
    auto card=box(shade,0,0,620,326,panel,16);
    lv_obj_center(card);
    lv_obj_set_style_border_color(card,lv_color_hex(prefs::color(0x36546c)),0);
    lv_obj_set_style_border_width(card,1,0);
    label(card,36,28,"Set indicator LED",teal,20);
    int y=70;
    for(auto& line:{name,endpoint,tr("Current state")+"   /   "+(current.empty()?"-":tr(current))}){
        auto text=label(card,36,y,line,y==70?ink:muted);
        lv_label_set_long_mode(text,LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_size(text,548,22);
        y+=24;
    }
    int x=36;
    for(const char* state:{"Lit","Blinking","Off"}){
        auto item=lv_obj_get_parent(button(card,x,156,172,state,[](lv_event_t* e){
            choice=static_cast<const char*>(lv_obj_get_user_data(static_cast<lv_obj_t*>(lv_event_get_current_target(e))));
            closing=true;
        }));
        lv_obj_set_user_data(item,const_cast<char*>(state));
        choices[state]=item;x+=188;
    }
    auto hint=label(card,36,210,"The LED helps you find this device in the rack.",muted);
    lv_obj_set_width(hint,548);
    box(card,36,246,548,1,0x36546c,0);
    cancelButton=lv_obj_get_parent(button(card,450,264,134,"Cancel",[](lv_event_t*){closing=true;}));
}
void key(const SDL_Event& ev){
    if(ev.type==SDL_KEYDOWN&&ev.key.keysym.sym==SDLK_ESCAPE){choice.clear();closing=true;}
}
// 選定後關閉視窗並回傳狀態，尚未選擇或取消時為空白。
string poll(){
    if(!shade||!closing)return "";
    lv_obj_delete(shade);
    shade=cancelButton=nullptr;choices.clear();closing=false;
    return choice;
}
}
// 完整結果寫入稽核，畫面只說明是否生效與下一步。
string ledMessage(const string& result){
    auto is=[&](const char* s){return result.rfind(s,0)==0;};
    if(is("Verified"))return tr("Indicator LED updated.");
    if(is("Skipped: already"))return tr("The indicator LED is already in this state.");
    if(is("Skipped: unsupported"))return tr("This BMC does not support changing the LED to this state.");
    if(is("Skipped: sign in"))return tr("Sign in before setting the indicator LED.");
    if(is("Skipped: not discovered"))return tr("This endpoint is outside the current discovery results. Rediscover before signing in.");
    if(is("Skipped"))return tr("Nothing was changed. Check the connection and sign in again.");
    if(is("Rejected: access"))return tr("The BMC denied the change. Check the account permissions or sign in again.");
    auto reason=[&](const char* text){return tr(text)+"   /   "+result.substr(result.find(": ")+2);};
    if(is("Rejected"))return reason("The BMC rejected the change.");
    if(is("Accepted"))return reason("The BMC accepted the change, but the LED has not updated yet.");
    return is("Unknown: ")?reason("LED change not confirmed. Check the device before retrying."):tr("LED change not confirmed. Check the device before retrying.");
}
