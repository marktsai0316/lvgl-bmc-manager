// 角色名稱由 BMC 提供，保留原文，只翻譯鎖定狀態。
string roleText06(const string& info){
    auto at=info.find(" / Locked");
    return at==string::npos?info:info.substr(0,at)+" / "+tr("Locked");
}
// 新增或刪除 BMC 本機帳號，以及變更 BIOS 密碼的視窗。送出前的檢查與關閉由主迴圈處理。
namespace accountDialog {
lv_obj_t *shade=nullptr,*nameField=nullptr,*passwordField=nullptr,*repeatField=nullptr,*oldField=nullptr,*roleList=nullptr,*problem=nullptr,*cancelButton=nullptr,*saveButton=nullptr;
lv_group_t* fields=nullptr;
enum Choice { Waiting, Cancel, Save };
Choice choice=Waiting;
bool removing=false,bios=false;
Option06 chosen; // 要刪除的帳號，或要變更的 BIOS 密碼
vector<string> roles;
lv_obj_t* frame(int height,const char* title,const string& device,bool danger){
    choice=Waiting;
    shade=box(lv_layer_top(),0,0,lv_pct(100),lv_pct(100),0,0);
    lv_obj_set_style_bg_color(shade,lv_color_hex(0x030915),0);
    lv_obj_set_style_bg_opa(shade,LV_OPA_70,0);
    lv_obj_set_clickable(shade,true);
    fields=lv_group_create();
    auto card=box(shade,0,0,620,height,panel,16);
    lv_obj_center(card);
    lv_obj_set_style_border_color(card,lv_color_hex(prefs::color(danger?0xff818a:0x36546c)),0);
    lv_obj_set_style_border_width(card,1,0);
    label(card,36,28,title,danger?0xff818a:teal,20);
    auto line=label(card,36,62,device,muted);
    lv_label_set_long_mode(line,LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_size(line,548,20);
    return card;
}
lv_obj_t* input(lv_obj_t* card,int x,int y,const char* title,int limit,bool hidden){
    label(card,x,y,title,muted);
    auto f=lv_textarea_create(card);
    lv_textarea_set_one_line(f,true);
    lv_textarea_set_max_length(f,limit);
    lv_textarea_set_password_mode(f,hidden);
    lv_obj_set_pos(f,x,y+24);lv_obj_set_size(f,266,46);
    lv_obj_set_style_text_font(f,lang10::font(14),0);
    lv_obj_set_style_bg_color(f,lv_color_hex(prefs::color(0x0a1525)),0);
    lv_obj_set_style_text_color(f,lv_color_hex(prefs::color(ink)),0);
    lv_obj_set_style_border_color(f,lv_color_hex(prefs::color(0x385875)),0);
    lv_obj_set_style_border_color(f,lv_color_hex(prefs::color(teal)),LV_STATE_FOCUSED);
    bindLoginField(fields,f);
    return f;
}
void finish(lv_obj_t* card,int y,const char* action,bool danger){
    problem=label(card,36,y,"",0xffbb76);
    lv_obj_set_width(problem,548);
    box(card,36,y+48,548,1,0x36546c,0);
    cancelButton=lv_obj_get_parent(button(card,232,y+66,150,"Cancel",[](lv_event_t*){choice=Cancel;}));
    saveButton=lv_obj_get_parent(button(card,398,y+66,186,action,[](lv_event_t*){choice=Save;},true));
    if(danger)lv_obj_set_style_bg_color(saveButton,lv_color_hex(prefs::color(0xff818a)),0);
}
void openAdd(const string& device,const Accounts06& rules){
    if(shade)return;
    removing=bios=false;chosen={};roles=rules.roles;
    auto card=frame(484,"Add BMC account",device,false);
    nameField=input(card,36,100,"Username",16,false);
    label(card,318,100,"Role",muted);
    roleList=lv_dropdown_create(card);
    lv_obj_set_pos(roleList,318,124);lv_obj_set_size(roleList,266,46);
    string options;
    for(auto& r:roles)options+=(options.empty()?"":"\n")+r;
    lv_dropdown_set_options(roleList,options.c_str());
    // 預設選權限較低的角色。
    for(const char* low:{"Operator","ReadOnly"}){
        auto at=find(roles.begin(),roles.end(),low);
        if(at!=roles.end())lv_dropdown_set_selected(roleList,uint32_t(at-roles.begin()));
    }
    for(auto o:{roleList,lv_dropdown_get_list(roleList)}){
        lv_obj_set_style_bg_color(o,lv_color_hex(prefs::color(0x0a1525)),0);
        lv_obj_set_style_text_color(o,lv_color_hex(prefs::color(ink)),0);
        lv_obj_set_style_text_font(o,lang10::font(14),0);
        lv_obj_set_style_border_color(o,lv_color_hex(prefs::color(0x385875)),0);
        lv_obj_set_style_border_width(o,1,0);
    }
    passwordField=input(card,36,184,"Password",64,true);
    repeatField=input(card,318,184,"Confirm password",64,true);
    label(card,36,264,tr("Password length")+"   "+to_string(rules.minimum)+" - "+to_string(rules.maximum),muted);
    auto hint=label(card,36,286,"The password is sent only to this BMC and is not saved on this computer.",muted);
    lv_obj_set_width(hint,548);
    label(card,36,308,"Some BMCs require upper and lower case letters, digits and symbols.",muted);
    finish(card,352,"Add account",false);
    focusLoginField(nameField);
}
void openRemove(const string& device,const Option06& row){
    if(shade)return;
    removing=true;bios=false;chosen=row;
    auto card=frame(412,"Delete BMC account?",device,true);
    auto line=label(card,36,96,row.name+"   /   "+roleText06(row.info)+"   /   "+tr(row.current),ink);
    lv_label_set_long_mode(line,LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_size(line,548,20);
    auto hint=label(card,36,128,"This cannot be undone. Anyone or any tool using this account will lose access to the BMC.",0xffbb76);
    lv_obj_set_width(hint,548);
    nameField=input(card,36,186,"Type the account name to confirm.",64,false);
    finish(card,280,"Delete account",true);
    focusLoginField(nameField);
}
void openBios(const string& device,const Option06& row){
    if(shade)return;
    removing=false;bios=true;chosen=row;
    const bool ask=!row.action.empty(); // 寫入待生效設定時無法核對目前密碼
    auto card=frame(ask?484:400,"Change BIOS password",device,false);
    auto line=label(card,36,ask?124:96,row.title.empty()?row.name:row.title,ink);
    lv_label_set_long_mode(line,LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_size(line,ask?266:548,20);
    int y=130;
    if(ask){oldField=input(card,318,100,"Current password",128,true);y=184;}
    passwordField=input(card,36,y,"New password",128,true);
    repeatField=input(card,318,y,"Confirm password",128,true);
    label(card,36,y+80,tr("Password length")+"   "+to_string(row.low)+" - "+to_string(row.high),muted);
    label(card,36,y+102,"The password is sent only to this BMC and is not saved on this computer.",muted);
    if(ask)label(card,36,y+124,"Leave the current password empty if none is set.",muted);
    label(card,36,y+(ask?146:124),"If this password is lost, you may not be able to enter BIOS setup.",0xffbe68);
    finish(card,y+(ask?174:148),"Change password",false);
    focusLoginField(ask?oldField:passwordField);
}
string name(){return lv_textarea_get_text(nameField);}
string password(){return lv_textarea_get_text(passwordField);}
string oldPassword(){return oldField?lv_textarea_get_text(oldField):"";}
string role(){
    auto n=lv_dropdown_get_selected(roleList);
    return n<roles.size()?roles[n]:"";
}
// 保留輸入內容，讓使用者修正後再送出。
void fail(const string& text){lv_label_set_text(problem,tr(text).c_str());}
bool matches(){return string(lv_textarea_get_text(passwordField))==lv_textarea_get_text(repeatField);}
void close(){
    if(!shade)return;
    for(auto f:{passwordField,repeatField,oldField})if(f)lv_textarea_set_text(f,"");
    lv_obj_delete(shade);lv_group_delete(fields);
    shade=nameField=passwordField=repeatField=oldField=roleList=problem=cancelButton=saveButton=nullptr;
    fields=nullptr;choice=Waiting;bios=false;
}
void key(const SDL_Event& ev){
    if(ev.type==SDL_KEYDOWN&&ev.key.keysym.sym==SDLK_ESCAPE){choice=Cancel;return;}
    auto field=lv_group_get_focused(fields);
    if(field&&loginKey(field,ev))choice=Save;
}
Choice poll(){
    auto result=choice;choice=Waiting;
    if(shade&&result==Cancel)close();
    return result;
}
}
// 完整結果寫入稽核，畫面說明是否生效與下一步。
string accountMessage06(const string& result,bool removing){
    auto is=[&](const char* s){return result.rfind(s,0)==0;};
    auto reason=[&](const char* text){return tr(text)+"   /   "+result.substr(result.find(": ")+2);};
    if(is("Verified"))return tr(removing?"Account deleted.":"Account added.");
    if(!removing&&is("Rejected: HTTP 400")){
        auto has=[&](const char* s){return result.find(s)!=string::npos;};
        if(has(" UserName"))return reason("The BMC rejected the username. Try another name.");
        if(has("Password"))return reason("The BMC rejected the password. Mix letter case, digits and symbols.");
        if(has("PropertyValueFormatError"))return reason("Username or password format rejected. Mix letter case, digits and symbols in the password.");
    }
    if(is("Rejected: "))return reason("The BMC rejected the change.");
    if(is("Disabled, not deleted: "))return reason("The account is disabled, but the BMC did not allow deleting it. Reload and check.");
    if(is("Accepted, but"))return tr("The account was added with a different role or state. Reload and check.");
    if(is("Accepted")||is("Unknown result"))return tr("The change is not confirmed. Reload and check the account list before retrying.");
    return tr(result);
}
