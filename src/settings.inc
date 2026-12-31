// 先編輯偏好草稿，事件回呼結束後再由主迴圈套用。
namespace settings {
using namespace prefs;
const char* names[]={"General","Display","Discovery","Monitoring","Notifications","Security","User management","Database","Advanced"};
const char* icons[]={LV_SYMBOL_SETTINGS,LV_SYMBOL_IMAGE,LV_SYMBOL_REFRESH,LV_SYMBOL_CHARGE,LV_SYMBOL_BELL,LV_SYMBOL_KEYBOARD,LV_SYMBOL_LIST,LV_SYMBOL_SAVE,LV_SYMBOL_EDIT};
lv_obj_t *overlay=nullptr,*page,*nav[9],*apply,*ok,*cancel,*resetButton,*message,*controls[Count],*interval,*rangeField=nullptr,*folderText=nullptr;
int tab=0;
bool dirty=false;
enum Request {None,Apply,Accept,BackupNow,Diagnostic,PickFolder,ToDevices,ToSensors};
Request request=None;
string range,identity,role,group,dataFolder;
bool simulation=true;
vector<string> users;
int userPage=0;
string lang(int id){return id?lang10::codes.at(id-1):"auto";}
void feedback(string text){lv_label_set_text(message,tr(text).c_str());}
void buttons(){
    auto b=lv_obj_get_parent(apply);
    lv_obj_set_clickable(b,edited());
    lv_obj_set_style_bg_color(b,lv_color_hex(color(edited()?teal:0x203851)),0);
    lv_obj_set_style_text_color(apply,lv_color_hex(color(edited()?0x071922:muted)),0);
}
void choose(int k,int value){
    if(!allowed(k)||value<0||value>fields[k].max)return;
    changes[k]=value;
    if(k==Desktop&&!value){changes[Sound]=0;dirty=true;}
    if(k==Sound&&value){changes[Desktop]=1;dirty=true;}
    buttons();feedback("");
}
string options(int k){
    switch(k){
    case Language:return tr("System")+"\nEnglish\nChinese (TW)\nChinese (CN)\nJapanese\nKorean\nFrench";
    case Theme:return tr("Dark")+"\n"+tr("Light");
    case Temp:return tr("Celsius")+"\n"+tr("Fahrenheit");
    case Clock:return "24 h\n12 h";
    case Size:return "1280 x 800\n1440 x 900\n1600 x 1000";
    case Font:return "14 px\n16 px";
    case Timeout:return "2.5 s\n5 s\n10 s";
    case Retention:return "30\n60\n90";
    case Idle:return tr("Off")+"\n5\n15\n30\n60";
    default:return "";
    }
}
void setting(int k,int y){
    auto opts=options(k);
    label(page,12,y+10,fields[k].name,allowed(k)?ink:muted);
    lv_obj_t* o;
    if(k==Poll){
        o=lv_slider_create(page);lv_obj_set_pos(o,381,y+16);lv_obj_set_size(o,170,8);
        lv_slider_set_range(o,0,3);lv_slider_set_value(o,changes[k],LV_ANIM_OFF);
        interval=label(page,590,y+10,to_string(periods[changes[k]])+" s",teal);
    }else if(!opts.empty()){
        o=lv_dropdown_create(page);lv_obj_set_pos(o,380,y);lv_obj_set_size(o,262,40);
        lv_obj_set_style_text_font(o,lang10::font(14),0);
        lv_obj_set_style_bg_color(o,lv_color_hex(color(0x203851)),0);
        lv_obj_set_style_text_color(o,lv_color_hex(color(ink)),0);
        lv_obj_set_style_border_color(o,lv_color_hex(0x456581),0);
        lv_obj_set_style_border_width(o,1,0);
        lv_dropdown_set_options(o,opts.c_str());lv_dropdown_set_selected(o,changes[k]);
        auto list=lv_dropdown_get_list(o);
        if(list)lv_obj_set_style_text_font(list,lang10::font(14),0);
    }else{
        o=lv_switch_create(page);lv_obj_set_pos(o,586,y+6);lv_obj_set_size(o,56,28);
        lv_obj_set_style_bg_color(o,lv_color_hex(color(teal)),LV_PART_INDICATOR|LV_STATE_CHECKED);
        lv_obj_set_style_bg_color(o,lv_color_hex(color(0x456581)),0);
        if(changes[k])lv_obj_add_state(o,LV_STATE_CHECKED);
    }
    controls[k]=o;
    if(!allowed(k)){lv_obj_add_state(o,LV_STATE_DISABLED);return;}
    lv_obj_add_event_cb(o,[](lv_event_t* e){
        int key=int(reinterpret_cast<uintptr_t>(lv_event_get_user_data(e)));
        auto ctrl=controls[key];
        int value=key==Poll?lv_slider_get_value(ctrl):options(key).empty()?
            lv_obj_has_state(ctrl,LV_STATE_CHECKED):lv_dropdown_get_selected(ctrl);
        choose(key,value);
        if(key==Poll)lv_label_set_text(interval,(to_string(periods[changes[key]])+" s").c_str());
    },LV_EVENT_VALUE_CHANGED,reinterpret_cast<void*>(uintptr_t(k)));
}
void rangeSetting(int y){
    label(page,12,y+10,"Default scan range",rangeAllowed?ink:muted);
    rangeField=rangeText(page,380,y,262);
    lv_obj_set_style_text_font(rangeField,lang10::font(14),0);
    lv_obj_set_style_bg_color(rangeField,lv_color_hex(color(0x203851)),0);
    lv_obj_set_style_text_color(rangeField,lv_color_hex(color(ink)),0);
    lv_obj_set_style_border_color(rangeField,lv_color_hex(0x456581),0);
    lv_obj_set_style_border_color(rangeField,lv_color_hex(color(teal)),LV_STATE_FOCUSED);
    lv_obj_set_style_border_width(rangeField,1,0);
    lv_textarea_set_placeholder_text(rangeField,builtinRange.c_str());
    lv_textarea_set_text(rangeField,rangeDraft.c_str());
    if(!rangeAllowed)lv_obj_add_state(rangeField,LV_STATE_DISABLED);
}
// 事件、感測器、BIOS 與診斷資訊的匯出位置。備份仍在資料目錄，還原時才找得到。
void folderSetting(int y){
    label(page,12,y+10,"Save folder",ink);
    button(page,380,y,152,"Choose folder",[](lv_event_t*){request=PickFolder;});
    button(page,540,y,102,"Use default",[](lv_event_t*){folderDraft.clear();dirty=true;feedback("");});
    folderText=label(page,12,y+48,folderDraft.empty()?dataFolder:folderDraft,folderDraft.empty()?muted:teal);
    lv_obj_set_size(folderText,630,20);
    lv_label_set_long_mode(folderText,LV_LABEL_LONG_MODE_DOTS);
}
// 點選欄位後才接收文字。Esc 還原為已儲存的範圍，按「套用」或「確定」才會存檔。
void key(const SDL_Event& e){
    if(!rangeField||!rangeAllowed||request!=None||!lv_obj_has_state(rangeField,LV_STATE_FOCUSED))return;
    editKey(rangeField,e);
    if(e.type==SDL_KEYDOWN){
        auto k=e.key.keysym.sym;
        if(k==SDLK_a&&(e.key.keysym.mod&KMOD_CTRL))lv_textarea_set_text(rangeField,"");
        if(k==SDLK_ESCAPE)lv_textarea_set_text(rangeField,savedRange.c_str());
        if((k==SDLK_RETURN||k==SDLK_KP_ENTER)&&!e.key.repeat&&edited()){request=Apply;return;}
    }
    if(rangeDraft==lv_textarea_get_text(rangeField))return;
    rangeDraft=lv_textarea_get_text(rangeField);
    buttons();feedback("");
}
void render(){
    dirty=false;rangeField=nullptr;lv_obj_clean(page);fill(begin(controls),end(controls),nullptr);
    for(int i=0;i<9;i++){
        lv_obj_set_style_bg_color(nav[i],lv_color_hex(color(i==tab?0x193d49:0x101f32)),0);
        lv_obj_set_style_text_color(lv_obj_get_child(nav[i],0),lv_color_hex(color(i==tab?teal:muted)),0);
    }
    label(page,12,8,names[tab],ink,28);
    int y=78;
    for(int k=0;k<Count;k++)if(fields[k].tab==tab){setting(k,y);y+=tab?56:50;}
    auto note=[&](string s){
        auto t=label(page,12,y+6,tr(s),muted);lv_obj_set_width(t,633);y+=56;
    };
    if(tab==0)folderSetting(y);
    if(tab==2){
        rangeSetting(y);y+=56;
        note(tr("Current scan range")+"   /   "+tr(range));
        note("The default applies now and at startup. A --scope argument takes priority.");
    }
    if(tab==3){
        note("Monitoring > Sensors & history");
        button(page,12,y,250,"Monitoring",[](lv_event_t*){request=ToSensors;});
    }
    if(tab==4)note("BMC_NOTIFY / BMC_SMTP / BMC_WEBHOOK");
    if(tab==5){
        note("Devices > Saved credentials");
        button(page,12,y,250,"Devices",[](lv_event_t*){request=ToDevices;});
        y+=70;note("Certificates are confirmed by fingerprint in Discovery.");
    }
    if(tab==6){
        note(identity);note(role+"   /   "+group);
        if(admin){
            note("access_admin.exe   /   "+to_string(users.size()));
            for(int n=userPage;n<min(userPage+5,int(users.size()));n++)note(users[n]);
            if(users.size()>5)button(page,476,520,150,"Next",[](lv_event_t*){
                userPage+=5;if(userPage>=int(users.size()))userPage=0;dirty=true;
            });
        }
    }
    if(tab==7){
        if(admin){
            button(page,12,y,250,"Backup inventory",[](lv_event_t*){request=BackupNow;});
            y+=65;note("Restore at startup");note("manager.exe --restore <snapshot.sqlite>");
            note("Automatic cleanup");note(tr("Retention (days)")+"   /   "+to_string(days[saved[Retention]]));
        }else note("Access denied for this role or group.");
    }
    if(tab==8){
        note(tr("Simulator")+"   /   "+tr(simulation?"On":"Off"));note("Simulator mode is fixed at launch.");
        button(page,12,y,268,"Export diagnostics",[](lv_event_t*){request=Diagnostic;});
    }
    buttons();
}
void close(){
    if(!overlay)return;
    lv_obj_delete(overlay);overlay=rangeField=nullptr;revert();request=None;dirty=false;
}
void open(int index=0){
    if(overlay)return;
    revert();tab=index;request=None;userPage=0;
    overlay=box(lv_screen_active(),0,0,lv_pct(100),lv_pct(100),0x040b15,0);
    lv_obj_set_style_bg_opa(overlay,LV_OPA_80,0);lv_obj_set_clickable(overlay,true);
    auto panelRoot=box(overlay,0,0,1000,700,panel,16);lv_obj_center(panelRoot);
    auto rail=box(panelRoot,0,0,260,700,0x101f32,0);
    label(rail,26,32,"Settings",teal,28);
    for(int i=0;i<9;i++){
        auto t=button(rail,12,103+i*58,236,string(icons[i])+"   "+tr(names[i]),[](lv_event_t* e){
            for(int n=0;n<9;n++)if(lv_event_get_current_target(e)==nav[n]){
                tab=n;dirty=true;feedback("");break;
            }
        });
        nav[i]=lv_obj_get_parent(t);lv_obj_align(t,LV_ALIGN_LEFT_MID,12,0);
    }
    page=box(panelRoot,282,24,690,566,panel,0);
    message=label(panelRoot,295,591,"",teal);lv_obj_set_width(message,666);
    resetButton=button(panelRoot,295,633,201,"Restore defaults",[](lv_event_t*){reset();dirty=true;feedback("");});
    cancel=button(panelRoot,537,633,130,"Cancel",[](lv_event_t*){request=None;dirty=false;lv_obj_delete_async(overlay);overlay=rangeField=nullptr;revert();});
    apply=button(panelRoot,681,633,132,"Apply",[](lv_event_t*){if(edited())request=Apply;});
    ok=button(panelRoot,827,633,137,"OK",[](lv_event_t*){request=Accept;},true);
    render();
}
}
