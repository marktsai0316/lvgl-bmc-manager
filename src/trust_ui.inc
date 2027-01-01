// 首次連線或憑證變更時，由管理員核對指紋。關閉視窗由主迴圈處理。
namespace trustDialog {
lv_obj_t *shade=nullptr,*cancelButton,*confirmButton;
enum Choice { Waiting, Cancel, Confirm };
Choice choice=Waiting;
CertIssue issue;
bool removing=false; // 目前的視窗用於取消已確認的憑證
string halves(const string& fingerprint){
    return fingerprint.size()==95?fingerprint.substr(0,47)+"\n"+fingerprint.substr(48):fingerprint;
}
void open(const CertIssue& item,bool allowed){
    if(shade)return;
    choice=Waiting;issue=item;removing=false;
    bool changed=!item.previous.empty();
    shade=box(lv_layer_top(),0,0,lv_pct(100),lv_pct(100),0,0);
    lv_obj_set_style_bg_color(shade,lv_color_hex(0x030915),0);
    lv_obj_set_style_bg_opa(shade,LV_OPA_70,0);
    lv_obj_set_clickable(shade,true);
    int extra=changed?84:0;
    auto card=box(shade,0,0,860,520+extra,panel,16);
    lv_obj_center(card);
    lv_obj_set_style_border_color(card,lv_color_hex(prefs::color(changed?0xff818a:0x36546c)),0);
    lv_obj_set_style_border_width(card,1,0);
    label(card,36,28,changed?"BMC certificate changed":"Confirm BMC certificate",changed?0xff818a:teal,20);
    label(card,36,66,item.endpoint,ink,20);
    auto hint=label(card,36,104,changed?"This certificate differs from the one confirmed before. Continue only if you know why it was replaced.":
        "Compare this fingerprint with the BMC console or another trusted source. Do not confirm if they differ.",ink);
    lv_obj_set_width(hint,788);
    label(card,36,166,"SHA-256 fingerprint",muted);
    label(card,36,192,halves(item.cert.fingerprint),ink,16);
    if(changed){
        label(card,36,250,"Previously confirmed",muted);
        label(card,36,276,halves(item.previous),muted,16);
    }
    auto row=[&](int y,const char* name,const string& text){
        label(card,36,y+extra,name,muted);
        auto t=label(card,150,y+extra,text,ink);
        lv_label_set_long_mode(t,LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_size(t,674,22);
    };
    row(256,"Subject",item.cert.subject);
    row(288,"Issuer",item.cert.issuer);
    row(320,"Valid",item.cert.from+"  -  "+item.cert.until);
    auto effect=label(card,36,364+extra,allowed?"After confirmation, passwords may be sent to this device. A different certificate will be blocked.":
        "An administrator must confirm this certificate.",allowed?muted:0xffc467);
    lv_obj_set_width(effect,788);
    box(card,36,424+extra,788,1,0x36546c,0);
    cancelButton=lv_obj_get_parent(button(card,allowed?398:644,450+extra,180,"Cancel",[](lv_event_t*){choice=Cancel;}));
    confirmButton=allowed?lv_obj_get_parent(button(card,594,450+extra,230,"Fingerprint matches",[](lv_event_t*){choice=Confirm;},true)):nullptr;
}
void openRemoval(const string& endpoint,const CertInfo& cert){
    if(shade)return;
    choice=Waiting;issue={endpoint,cert,""};removing=true;
    shade=box(lv_layer_top(),0,0,lv_pct(100),lv_pct(100),0,0);
    lv_obj_set_style_bg_color(shade,lv_color_hex(0x030915),0);
    lv_obj_set_style_bg_opa(shade,LV_OPA_70,0);
    lv_obj_set_clickable(shade,true);
    auto card=box(shade,0,0,860,360,panel,16);
    lv_obj_center(card);
    lv_obj_set_style_border_color(card,lv_color_hex(prefs::color(0x36546c)),0);
    lv_obj_set_style_border_width(card,1,0);
    label(card,36,28,"Remove certificate trust?",teal,20);
    label(card,36,66,endpoint,ink,20);
    auto hint=label(card,36,104,"The certificate will be checked again, any open session for this device will end, and its custom name will be deleted. Other device records and history are kept.",ink);
    lv_obj_set_width(hint,788);
    label(card,36,166,"SHA-256 fingerprint",muted);
    label(card,36,192,halves(issue.cert.fingerprint),ink,16);
    box(card,36,264,788,1,0x36546c,0);
    cancelButton=lv_obj_get_parent(button(card,374,290,180,"Cancel",[](lv_event_t*){choice=Cancel;}));
    confirmButton=lv_obj_get_parent(button(card,570,290,254,"Remove certificate trust",[](lv_event_t*){choice=Confirm;},true));
}
// 只供檢視。live 是裝置目前提供的憑證，讀取失敗時為空；known 是本機確認過的憑證。
void openView(const string& endpoint,const CertInfo& live,const CertInfo& known){
    if(shade)return;
    choice=Waiting;issue={endpoint,live,known.fingerprint};removing=false;
    const bool read=!live.pin.empty(),pinned=!known.pin.empty(),same=read&&pinned&&live.pin==known.pin;
    const bool changed=read&&pinned&&!same,both=pinned&&live.fingerprint!=known.fingerprint;
    shade=box(lv_layer_top(),0,0,lv_pct(100),lv_pct(100),0,0);
    lv_obj_set_style_bg_color(shade,lv_color_hex(0x030915),0);
    lv_obj_set_style_bg_opa(shade,LV_OPA_70,0);
    lv_obj_set_clickable(shade,true);
    const int extra=read&&both?84:0;
    auto card=box(shade,0,0,860,(read?452:360)+extra,panel,16);
    lv_obj_center(card);
    lv_obj_set_style_border_color(card,lv_color_hex(prefs::color(changed?0xff818a:0x36546c)),0);
    lv_obj_set_style_border_width(card,1,0);
    label(card,36,28,"BMC certificate",teal,20);
    label(card,36,66,endpoint,ink,20);
    auto hint=label(card,36,104,!read?"The certificate could not be read. Check the device's power and network, then try again.":
        same?"Matches the certificate confirmed on this computer.":
        changed?"This certificate differs from the one confirmed before. Do not sign in until you know why it was replaced.":
        "No fingerprint for this device is confirmed on this computer.",same?teal:changed?0xff818a:0xffc467);
    lv_obj_set_width(hint,788);
    int y=158;
    auto print=[&](const char* title,const string& value,int tint){
        label(card,36,y,title,muted);label(card,36,y+26,halves(value),tint,16);y+=84;
    };
    if(read)print("SHA-256 fingerprint",live.fingerprint,ink);
    if(both)print("Previously confirmed",known.fingerprint,muted);
    if(read)for(auto& [name,text]:{pair<const char*,string>{"Subject",live.subject},{"Issuer",live.issuer},{"Valid",live.from+"  -  "+live.until}}){
        label(card,36,y,name,muted);
        auto t=label(card,150,y,text,ink);
        lv_label_set_long_mode(t,LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_size(t,674,22);
        y+=32;
    }
    const int line=(read?358:266)+extra;
    box(card,36,line,788,1,0x36546c,0);
    confirmButton=nullptr;
    cancelButton=lv_obj_get_parent(button(card,644,line+24,180,"Close",[](lv_event_t*){choice=Cancel;}));
}
void key(const SDL_Event& ev){
    if(ev.type==SDL_KEYDOWN&&ev.key.keysym.sym==SDLK_ESCAPE)choice=Cancel;
}
Choice poll(){
    auto result=choice;
    if(shade&&result!=Waiting){
        lv_obj_delete(shade);
        shade=cancelButton=confirmButton=nullptr;
        choice=Waiting;
    }
    return result;
}
}
