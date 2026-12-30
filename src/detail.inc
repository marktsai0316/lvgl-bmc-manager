// 與主視窗共用 LVGL 元件。背景登入只傳回資料，不直接操作畫面。
Inventory devices;
extern map<string,string> lastPower;
vector<Node> rows;
Node selected;
bool managedOnly=false,confirmRemove=false;
lv_obj_t *detail=nullptr,*profileInput,*userInput,*passwordInput,*note,*saveSwitch,*submitBtn,*summary,*listBtn,*nameLabel,*renameBtn,*ledBtn;
lv_group_t* inputs;
future<Device> pending;
void draw();
void configure113();
#include "monitor.inc"
#include "controller_ui.inc"
#include "rename_ui.inc"
#include "led_ui.inc"
void closeDetail(){
    if(pending.valid()) return;
    lv_textarea_set_text(passwordInput,"");
    lv_obj_delete_async(detail);detail=nullptr;
    draw();
}
lv_obj_t* input(int x,int y,const char* title,string value,bool hidden=false){
    label(detail,x,y,title,muted);
    auto f=lv_textarea_create(detail);
    lv_textarea_set_one_line(f,true);
    lv_textarea_set_max_length(f,hidden?128:48);
    lv_obj_set_pos(f,x,y+26);lv_obj_set_size(f,390,48);
    lv_obj_set_style_bg_color(f,lv_color_hex(prefs::color(0x0a1525)),0);
    lv_obj_set_style_text_color(f,lv_color_hex(prefs::color(ink)),0);
    lv_obj_set_style_border_color(f,lv_color_hex(prefs::color(0x385875)),0);
    lv_obj_set_style_border_color(f,lv_color_hex(prefs::color(teal)),LV_STATE_FOCUSED);
    lv_textarea_set_password_mode(f,hidden);
    if(!hidden) lv_textarea_set_accepted_chars(f,"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-.@ ");
    lv_textarea_set_text(f,value.c_str());
    bindLoginField(inputs,f);
    return f;
}
void showSummary(){
    auto it=devices.find(selected.uuid);
    powerShown=powerText(selected.uuid);summaryShown=summaryState(selected.uuid);
    controllerRows(summary,it==devices.end()?nullptr:&it->second,
        powerShown.empty()?"":lastPower[selected.uuid],powerLive(selected.uuid));
    if(it!=devices.end())selected.name=displayName(it->second);
    lv_label_set_text(nameLabel,selected.name.c_str());
    lv_obj_set_hidden(renameBtn,it==devices.end()||!permitted09('m',selected.uuid));
    lv_obj_set_hidden(ledBtn,it==devices.end()||!permitted09('p',selected.uuid));
}
lv_obj_t *savedLabel,*credentialDialog=nullptr;
string currentProfile(){return lv_textarea_get_text(profileInput);}
string currentUser(){return lv_textarea_get_text(userInput);}
void refreshSaved(){
    if(!access09::user.can('s')){lv_label_set_text(savedLabel,"Saved credentials restricted");return;}
    auto s=savedState(currentProfile(),currentUser());
    lv_label_set_text(savedLabel,tr(s==SavedState::Saved?"Password saved: Yes":
        s==SavedState::Missing?"Password saved: No":"Password saved: Unavailable").c_str());
}
void resetSave(){
    resetPasswordSwitch(saveSwitch);
}
void submit(bool save=false){
    if(pending.valid()) return;
    auto found=find_if(report.nodes.begin(),report.nodes.end(),[](const Node& n){
        return n.uuid==selected.uuid && n.endpoint==selected.endpoint;
    });
    if(found==report.nodes.end()){
        lv_label_set_text(note,"This endpoint is outside the current discovery results. Rediscover before signing in.");
        return;
    }
    auto node=selected;node.name=found->name; // 儲存目前回報的名稱，自訂名稱另外保存
    if(!permitted09('m',selected.uuid)||((save||!*lv_textarea_get_text(passwordInput))&&!permitted09('s',selected.uuid))){
        lv_label_set_text(note,"Access denied. Operators must enter a one-time password.");return;
    }
    string pass=lv_textarea_get_text(passwordInput);
    lv_textarea_set_text(passwordInput,"");
    lv_label_set_text(note,"Verifying identity and opening a Redfish session...");
    pending=async(launch::async,authenticate,node,scope.lab,string(lv_textarea_get_text(profileInput)),
                  string(lv_textarea_get_text(userInput)),move(pass),save);
    resetSave();
}
pair<string,string> reviewed;
bool deletingPassword=false;
void reviewPassword(bool remove){
    if(!permitted09('s',selected.uuid)){lv_label_set_text(note,"Credential management restricted");return;}
    if(pending.valid() || credentialDialog)return;
    auto p=currentProfile(),u=currentUser();
    if(p.empty() || u.empty()){lv_label_set_text(note,"Enter profile and username.");return;}
    if(!remove && !*lv_textarea_get_text(passwordInput)){lv_label_set_text(note,"Enter a password to save.");return;}
    auto state=savedState(p,u);
    if(state==SavedState::Unavailable){lv_label_set_text(note,"Credential store unavailable.");return;}
    if(remove && state==SavedState::Missing){lv_label_set_text(note,"No saved password.");return;}
    reviewed={p,u}; deletingPassword=remove;
    credentialDialog=box(detail,0,0,1280,800,0x0a1525,0);
    lv_obj_set_clickable(credentialDialog,true);
    label(credentialDialog,80,55,remove?"Forget local password?":"Verify and save local password?",teal,28);
    label(credentialDialog,80,120,"Profile: "+p+"\nAccount: "+u+"\nBMC passwords and device records will be kept. Known devices sharing this login:",ink);
    string names;
    for(auto& item:devices){
        auto& d=item.second;
        if(d.profile==p && d.user==u)names+=d.node.endpoint+"    "+displayName(d)+"\n";
    }
    if(!remove)names+="Sign in to: "+selected.endpoint;
    auto list=lv_obj_create(credentialDialog);
    lv_obj_set_pos(list,80,210);lv_obj_set_size(list,1100,410);
    label(list,0,0,names.empty()?"No known devices":names,0x203851);
    button(credentialDialog,80,665,180,"Cancel",[](lv_event_t*){
        lv_obj_delete_async(credentialDialog);credentialDialog=nullptr;
    });
    button(credentialDialog,860,665,280,remove?"Confirm forget":"Verify and save",[](lv_event_t*){
        lv_obj_delete_async(credentialDialog);credentialDialog=nullptr;
        if(reviewed!=make_pair(currentProfile(),currentUser()) || pending.valid()){
            lv_label_set_text(note,"Login changed. Review again.");return;
        }
        try{
            sensitive09('s',[]{
            if(!deletingPassword){submit(true);return;}
            forgetPassword(reviewed.first,reviewed.second);
            lv_textarea_set_text(passwordInput,"");resetSave();
            lv_label_set_text(note,"Saved password removed. Device records kept.");
            refreshSaved();
            });
        }catch(const exception& e){lv_label_set_text(note,e.what());}
        refreshSaved();
    },true);
}
bool installing07(const string&);
void signIn(){
    // 更新程序仍使用原本的登入，結束後才能重新登入。
    if(installing07(selected.uuid)){lv_label_set_text(note,tr("A firmware update is in progress.").c_str());return;}
    if(saveSwitch && lv_obj_has_state(saveSwitch,LV_STATE_CHECKED) && *lv_textarea_get_text(passwordInput)) reviewPassword(false);
    else submit();
}
void pollLogin(){
    if(!pending.valid() || pending.wait_for(chrono::seconds(0))!=future_status::ready) return;
    try{
        auto d=pending.get();
        if(!permitted09('m',d.node.uuid))throw runtime_error("Login access revoked");
        storeDevice(d);
        if(devices.count(d.node.uuid))d.alias=devices.at(d.node.uuid).alias;
        streams.erase(d.node.uuid);
        lastPower[d.node.uuid]=d.hostPower;
        devices[d.node.uuid]=d;
        showSummary();
        lv_label_set_text(note,"Managed. Open Sensors for readings and history. Turn Live off to end polling.");
        if(resumeSensors)openSensors();
    }catch(const exception& e){lv_label_set_text(note,e.what());}
    refreshSaved();
}
// 自訂名稱寫入稽核紀錄，不會傳給裝置。
void pollRename(){
    if(renameDialog::poll()!=renameDialog::Save)return;
    try{
        if(!permitted09('m',selected.uuid)||!devices.count(selected.uuid))throw runtime_error("Access restricted");
        auto& d=devices.at(selected.uuid);
        auto name=renameDialog::text==d.node.name?"":renameDialog::text;
        if(name==d.alias)return;
        renameDevice(selected.uuid,name);
        auto before=displayName(d);
        d.alias=name;
        logPower(0,{selected.uuid,selected.endpoint,d.user},"Rename device",before+" -> "+displayName(d));
        showSummary();
        lv_label_set_text(note,tr("Device name saved.").c_str());
    }catch(const exception& e){lv_label_set_text(note,tr(e.what()).c_str());}
}
// 指示燈與電源使用相同權限，送出前後都寫入稽核。
string checkTarget(const Target&);
future<PowerResult> ledWork;
Target ledTarget;
string ledWanted;
void openLed(){
    if(pending.valid()||ledWork.valid()||!devices.count(selected.uuid))return;
    auto& d=devices.at(selected.uuid);
    Target t{selected.uuid,d.node.endpoint,d.user};
    auto blocked=permitted09('p',t.uuid)?checkTarget(t):"Skipped: access denied";
    if(!blocked.empty()){lv_label_set_text(note,ledMessage(blocked).c_str());return;}
    ledTarget=t;
    ledDialog::open(displayName(d),d.node.endpoint,d.led);
}
void pollLed(){
    auto wanted=ledDialog::poll();
    if(!wanted.empty()&&!ledWork.valid()){
        ledWanted=wanted;
        string blocked;
        try{
            blocked=permitted09('p',ledTarget.uuid)?checkTarget(ledTarget):"Skipped: access denied";
            logPower(0,ledTarget,"Indicator LED "+wanted,blocked.empty()?"Dispatching":blocked);
            if(blocked.empty()){
                ledWork=async(launch::async,devices.at(ledTarget.uuid).indicate,wanted);
                lv_label_set_text(note,tr("Setting the indicator LED...").c_str());
            }
        }catch(const exception& e){blocked=e.what();}
        if(!blocked.empty())lv_label_set_text(note,ledMessage(blocked).c_str());
        return;
    }
    if(!ledWork.valid()||ledWork.wait_for(chrono::seconds(0))!=future_status::ready)return;
    PowerResult result;
    try{result=ledWork.get();}catch(...){result.result="Unknown: worker error";}
    auto it=devices.find(ledTarget.uuid);
    if(it!=devices.end()&&!result.state.empty())it->second.led=result.state;
    auto text=ledMessage(result.result);
    try{logPower(0,ledTarget,"Indicator LED "+ledWanted,result.result);}
    catch(const exception& e){text+="   /   "+string(e.what());}
    if(detail&&selected.uuid==ledTarget.uuid)lv_label_set_text(note,text.c_str());
}
void openDetail(Node n){
    if(detail) return;
    selected=n;resumeSensors=fromList=false;saveSwitch=nullptr;confirmRemove=false;
    detail=box(lv_screen_active(),0,0,lv_pct(100),lv_pct(100),0x0a1525,0);
    button(detail,60,40,162,LV_SYMBOL_LEFT "   Device list",[](lv_event_t*){closeDetail();});
    button(detail,1010,40,210,"Sensors & history",[](lv_event_t*){fromList=false;openSensors();},true);
    if(devices.count(n.uuid)&&access09::user.can('c'))
        button(detail,736,40,250,"Configuration",[](lv_event_t*){configure113();});
    nameLabel=label(detail,60,120,n.name,ink,28);
    lv_label_set_long_mode(nameLabel,LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_size(nameLabel,920,lv_font_get_line_height(lang10::font(28)));
    renameBtn=lv_obj_get_parent(button(detail,1010,112,210,LV_SYMBOL_EDIT "   "+tr("Rename"),[](lv_event_t*){
        if(pending.valid()||!devices.count(selected.uuid))return;
        auto& d=devices.at(selected.uuid);
        renameDialog::open(d.node.name,d.alias);
    },false,false));
    string source=n.announced?"SSDP + HTTPS":tr("Unknown");
    for(auto& entry:report.nodes)if(entry.uuid==n.uuid&&entry.endpoint==n.endpoint)
        source=entry.announced?"SSDP + HTTPS":"HTTPS";
    label(detail,60,172,n.endpoint+"     /     "+n.uuid+"     /     "+source,muted);
    box(detail,625,230,595,460,panel);
    summary=box(detail,60,230,540,460,panel);
    ledBtn=lv_obj_get_parent(button(detail,322,632,250,"Set indicator LED",[](lv_event_t*){openLed();}));
    showSummary();
    if(devices.count(n.uuid)) button(detail,88,632,215,"Remove from list",[](lv_event_t*){
        if(pending.valid()) return;
        if(installing07(selected.uuid)){lv_label_set_text(note,tr("A firmware update is in progress.").c_str());return;}
        if(!permitted09('m',selected.uuid)||!access09::user.global()){lv_label_set_text(note,"Removal requires global device management");return;}
        if(!confirmRemove){confirmRemove=true;lv_label_set_text(note,"Click Remove again to forget this local record. Shared credentials are kept.");return;}
        try{forgetDevice(selected.uuid);lastPower.erase(selected.uuid);streams.erase(selected.uuid);devices.erase(selected.uuid);closeDetail();}
        catch(const exception& e){lv_label_set_text(note,e.what());}
    });
    if(!access09::user.can('m')){
        label(detail,666,254,"Read only   /   Saved sensor history",teal,20);
        passwordInput=input(666,478,"","",true);
        lv_obj_set_hidden(passwordInput,true);
        note=label(detail,60,708,"Device sign-in is restricted for this role.",muted);
        return;
    }
    label(detail,666,254,"Credential profile",teal,20);
    Device d=devices.count(n.uuid)?devices.at(n.uuid):Device{};
    if(!devices.empty()) button(detail,1000,244,175,"Next profile",[](lv_event_t*){
        if(pending.valid()) return;
        vector<pair<string,string>> profiles;
        for(auto& item:devices) profiles.emplace_back(item.second.profile,item.second.user);
        sort(profiles.begin(),profiles.end());
        profiles.erase(unique(profiles.begin(),profiles.end()),profiles.end());
        pair<string,string> key{lv_textarea_get_text(profileInput),lv_textarea_get_text(userInput)};
        auto it=upper_bound(profiles.begin(),profiles.end(),key);
        if(it==profiles.end()) it=profiles.begin();
        lv_textarea_set_text(profileInput,it->first.c_str());
        lv_textarea_set_text(userInput,it->second.c_str());
        lv_textarea_set_text(passwordInput,"");
        resetSave();
    });
    profileInput=input(666,310,"Profile name",d.profile.empty()?(scope.lab?"Lab":""):d.profile);
    userInput=input(666,394,"Username",d.user.empty() && scope.lab?"operator":d.user);
    passwordInput=input(666,478,"Password   /   Leave blank to use saved credentials","",true);
    saveSwitch=passwordSwitch(detail,666,565,access09::user.can('s'));
    submitBtn=button(detail,900,565,195,"Sign in & manage",[](lv_event_t*){signIn();},true);
    savedLabel=label(detail,666,611,"",muted);
    button(detail,666,632,212,"Update password",[](lv_event_t*){reviewPassword(false);});
    button(detail,900,632,195,"Forget password",[](lv_event_t*){reviewPassword(true);});
    for(auto f:{profileInput,userInput})
        lv_obj_add_event_cb(f,[](lv_event_t*){
            resetSave();lv_textarea_set_text(passwordInput,"");refreshSaved();
        },LV_EVENT_VALUE_CHANGED,nullptr);
    refreshSaved();
    note=label(detail,60,708,scope.lab?"Simulation only   /   operator   /   "+labCode():"Use a trusted BMC only. Saving replaces the same profile and account.",teal);
    focusLoginField(scope.lab||(!d.profile.empty()&&!d.user.empty())?passwordInput:profileInput);
}
