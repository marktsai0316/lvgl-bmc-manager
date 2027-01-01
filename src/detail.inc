// 與主視窗共用 LVGL 元件。背景登入只傳回資料，不直接操作畫面。
Inventory devices;
extern map<string,string> lastPower,knownPower;
void refreshOptions04(const string&);
vector<Node> rows;
Node selected;
map<string,string> customNames; // 依 UUID 保存的自訂名稱，已納管的裝置另存於 alias
string reportedName;            // 開啟詳情時 BMC 回報的名稱
string shownName(const Node& n){
    auto it=devices.find(n.uuid);
    if(it!=devices.end())return it->second.alias.empty()?n.name:it->second.alias;
    auto name=customNames.find(n.uuid);
    return name==customNames.end()?n.name:name->second;
}
bool managedOnly=false,confirmRemove=false;
lv_obj_t *detail=nullptr,*profileInput,*userInput,*passwordInput,*note,*saveSwitch,*submitBtn,*summary,*listBtn,*nameLabel,*renameBtn,*ledBtn,*trustBtn,*certBtn,*removeBtn;
lv_group_t* inputs;
future<Device> pending;
void draw();
void configure113();
void removeTrust(const string& endpoint);
void navigate11(int);
extern string powerMessage;
bool toSensors=false; // 從監控清單進入登入畫面，登入成功後直接開啟感測器
int returnPage=0; // 從側欄頁面的裝置清單進入登入畫面，關閉後回到該頁。0 表示不是
void showLogin();
#include "monitor.inc"
#include "controller_ui.inc"
#include "rename_ui.inc"
#include "led_ui.inc"
void closeDetail(){
    if(pending.valid()) return;
    lv_textarea_set_text(passwordInput,"");
    lv_obj_delete_async(detail);detail=nullptr;
    draw();
    if(int page=returnPage){returnPage=0;if(page!=4)navigate11(page);} // 4 表示清單就在下層
}
// 移除前的提示。取消憑證確認限管理員，其他帳號移除時保留。
const char* removalHint(bool pinned,bool admin){
    if(!pinned)return "Click Remove from list again to delete this local record. Saved passwords are kept.";
    return admin?"Click Remove from list again to delete this local record and its certificate trust. Saved passwords are kept."
                :"Click Remove from list again to delete this local record. Only an administrator can remove its certificate trust.";
}
// 先取消憑證確認。無法取消時擲出例外，裝置紀錄不變。
void dropDevice(const string& uuid,const string& endpoint,bool pinned){
    if(pinned)removeTrust(endpoint);
    forgetDevice(uuid);customNames.erase(uuid);
    if(devices.count(uuid))haltSampling(devices.at(uuid));
    lastPower.erase(uuid);streams.erase(uuid);devices.erase(uuid);
    if(detail&&selected.uuid==uuid)closeDetail();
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
// 只有通過憑證驗證的裝置才能命名：指紋已確認，或目前的探索結果已驗證。
bool canRename(const Node& n){
    return permitted09('m',n.uuid)&&(!trust::find(n.endpoint).pin.empty()||
        any_of(report.nodes.begin(),report.nodes.end(),[&](auto& x){return x.uuid==n.uuid&&x.endpoint==n.endpoint;}));
}
// 已登入時以登入資訊蓋住登入表單，按「更換帳號或密碼」或登入結束後才顯示表單。
lv_obj_t* signedCard=nullptr;
bool formOpen=false;
bool signedIn(){
    auto it=devices.find(selected.uuid);
    return it!=devices.end()&&it->second.node.endpoint==selected.endpoint&&it->second.power;
}
bool formCovered(){return detail&&signedCard&&!lv_obj_is_hidden(signedCard);}
void showLogin(){
    formOpen=true;
    if(signedCard)lv_obj_set_hidden(signedCard,true);
    focusLoginField(passwordInput);
}
void coverForm(){
    if(!signedCard)return;
    if(!signedIn())formOpen=false; // 下次登入成功後再蓋住
    const bool covered=signedIn()&&!formOpen;
    if(!covered){lv_obj_set_hidden(signedCard,true);return;}
    auto& d=devices.at(selected.uuid);
    lv_obj_clean(signedCard);
    label(signedCard,41,24,"Signed in",teal,20);
    label(signedCard,41,80,"Credential profile",muted);label(signedCard,41,104,d.profile,ink);
    label(signedCard,41,146,"Username",muted);label(signedCard,41,170,d.user,ink);
    button(signedCard,41,226,330,"Change account or password",[](lv_event_t*){
        if(pending.valid())return;
        lv_textarea_set_text(passwordInput,"");
        lv_label_set_text(note,tr("Use a trusted BMC only. Saving replaces the same profile and account.").c_str());
        showLogin();
    });
    lv_obj_set_hidden(signedCard,false);
}
void showSummary(){
    auto it=devices.find(selected.uuid);
    powerShown=powerText(selected.uuid);summaryShown=summaryState(selected.uuid);
    controllerRows(summary,it==devices.end()?nullptr:&it->second,
        powerShown.empty()?"":lastPower[selected.uuid],powerLive(selected.uuid));
    if(it!=devices.end())reportedName=it->second.node.name;
    selected.name=reportedName;selected.name=shownName(selected);
    lv_label_set_text(nameLabel,selected.name.c_str());
    lv_obj_set_hidden(renameBtn,!canRename(selected));
    lv_obj_set_hidden(ledBtn,it==devices.end()||!permitted09('p',selected.uuid));
    // 只有以指紋確認過的端點才能取消，按鈕會佔用名稱右側的位置。
    bool trusted=access09::user.can('a')&&!trust::find(selected.endpoint).pin.empty();
    lv_obj_set_hidden(trustBtn,!trusted);
    lv_obj_set_width(nameLabel,trusted?660:920);
    coverForm();
}
lv_obj_t *savedLabel,*credentialDialog=nullptr;
void notice(const string& text){lv_label_set_text(note,lang10::say(text).c_str());}
string currentProfile(){return lv_textarea_get_text(profileInput);}
string currentUser(){return lv_textarea_get_text(userInput);}
void refreshSaved(){
    if(!access09::user.can('s')){lv_label_set_text(savedLabel,tr("Saved credentials restricted").c_str());return;}
    auto s=savedState(currentProfile(),currentUser());
    lv_label_set_text(savedLabel,tr(s==SavedState::Saved?"Password saved: Yes":
        s==SavedState::Missing?"Password saved: No":"Password saved: Unavailable").c_str());
}
void resetSave(){
    resetPasswordSwitch(saveSwitch);
}
bool inScope(const Node& n){
    if(scope.lab)return regex_match(n.endpoint,regex(R"(127\.0\.0\.[12]:184(4[1-9]|50))"));
    try{
        auto ip=parseScope(n.endpoint+"/32").first;
        return ip>=scope.first&&ip-scope.first<scope.count;
    }catch(...){return false;}
}
// 掃描尚未完成，或 BMC 當下沒有回應時，已納管裝置不在探索結果中，仍可登入。
// 登入會先核對憑證與 UUID 才送出密碼。群組受限的帳號仍須在掃描範圍內。
bool canCheck(const Node& n){
    auto it=devices.find(n.uuid);
    return it!=devices.end()&&it->second.node.endpoint==n.endpoint&&(inScope(n)||(!scope.lab&&access09::user.global()))&&
        none_of(report.nodes.begin(),report.nodes.end(),[&](auto& x){return x.uuid==n.uuid||x.endpoint==n.endpoint;});
}
void submit(bool save=false){
    if(pending.valid()) return;
    auto found=find_if(report.nodes.begin(),report.nodes.end(),[](const Node& n){
        return n.uuid==selected.uuid && n.endpoint==selected.endpoint;
    });
    if(found==report.nodes.end()){
        for(auto& c:report.issues)if(c.endpoint==selected.endpoint){
            lv_label_set_text(note,tr("Confirm the certificate in Discovery before signing in.").c_str());
            return;
        }
        if(!canCheck(selected)){
            notice("This endpoint is outside the current discovery results. Rediscover before signing in.");
            return;
        }
    }
    auto node=selected;node.name=found==report.nodes.end()?devices.at(selected.uuid).node.name:found->name; // 儲存目前回報的名稱，自訂名稱另外保存
    if(!permitted09('m',selected.uuid)||((save||!*lv_textarea_get_text(passwordInput))&&!permitted09('s',selected.uuid))){
        notice("Access denied. Operators must enter a one-time password.");return;
    }
    string pass=lv_textarea_get_text(passwordInput);
    lv_textarea_set_text(passwordInput,"");
    notice("Verifying identity and opening a Redfish session...");
    pending=async(launch::async,authenticate,node,scope.lab,string(lv_textarea_get_text(profileInput)),
                  string(lv_textarea_get_text(userInput)),move(pass),save);
    resetSave();
}
pair<string,string> reviewed;
bool deletingPassword=false;
void reviewPassword(bool remove){
    if(!permitted09('s',selected.uuid)){notice("Credential management restricted");return;}
    if(pending.valid() || credentialDialog)return;
    auto p=currentProfile(),u=currentUser();
    if(p.empty() || u.empty()){notice("Enter profile and username.");return;}
    if(!remove && !*lv_textarea_get_text(passwordInput)){notice("Enter a password to save.");return;}
    auto state=savedState(p,u);
    if(state==SavedState::Unavailable){notice("Credential store unavailable.");return;}
    if(remove && state==SavedState::Missing){notice("No saved password.");return;}
    reviewed={p,u}; deletingPassword=remove;
    credentialDialog=box(detail,0,0,1280,800,0x0a1525,0);
    lv_obj_set_clickable(credentialDialog,true);
    label(credentialDialog,80,55,remove?"Forget local password?":"Verify and save local password?",teal,28);
    label(credentialDialog,80,120,tr("Credential profile")+": "+p+"\n"+tr("Username")+": "+u+"\n"+tr("BMC passwords and device records will be kept. Known devices sharing this login:"),ink);
    string names;
    for(auto& item:devices){
        auto& d=item.second;
        if(d.profile==p && d.user==u)names+=d.node.endpoint+"    "+displayName(d)+"\n";
    }
    if(!remove)names+=tr("Sign in to: ")+selected.endpoint;
    auto list=lv_obj_create(credentialDialog);
    lv_obj_set_pos(list,80,210);lv_obj_set_size(list,1100,410);
    lv_obj_set_style_bg_color(list,lv_color_hex(prefs::color(panel)),0);
    lv_obj_set_style_border_color(list,lv_color_hex(prefs::color(0x36546c)),0);
    label(list,0,0,names.empty()?tr("No known devices"):names,ink);
    button(credentialDialog,80,665,180,"Cancel",[](lv_event_t*){
        lv_obj_delete_async(credentialDialog);credentialDialog=nullptr;
    });
    button(credentialDialog,860,665,280,remove?"Confirm forget":"Verify and save",[](lv_event_t*){
        lv_obj_delete_async(credentialDialog);credentialDialog=nullptr;
        if(reviewed!=make_pair(currentProfile(),currentUser()) || pending.valid()){
            notice("Login changed. Review again.");return;
        }
        try{
            sensitive09('s',[]{
            if(!deletingPassword){submit(true);return;}
            forgetPassword(reviewed.first,reviewed.second);
            lv_textarea_set_text(passwordInput,"");resetSave();
            notice("Saved password removed. Device records kept.");
            refreshSaved();
            });
        }catch(const exception& e){notice(e.what());}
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
        // 登入已核對身分，補回探索結果。
        if(none_of(report.nodes.begin(),report.nodes.end(),[&](auto& x){return x.uuid==d.node.uuid||x.endpoint==d.node.endpoint;}))
            report.nodes.push_back(d.node);
        storeDevice(d);
        if(devices.count(d.node.uuid))d.alias=devices.at(d.node.uuid).alias;
        else if(customNames.count(d.node.uuid))d.alias=customNames.at(d.node.uuid); // 沿用納管前的命名
        if(devices.count(d.node.uuid))haltSampling(devices.at(d.node.uuid));
        streams.erase(d.node.uuid);refreshOptions04(d.node.uuid);
        lastPower[d.node.uuid]=knownPower[d.node.uuid]=d.hostPower;
        devices[d.node.uuid]=d;
        formOpen=false;
        showSummary();
        notice("Managed. Open Sensors for readings and history. Turn Live off to end polling.");
        if(toSensors){toSensors=false;fromList=true;openSensors();} // 返回時回到監控清單
        else if(resumeSensors)openSensors();
        else if(returnPage){closeDetail();powerMessage="Signed in";return;}
    }catch(const exception& e){
        notice(e.what());
        // 立即列入待確認，不必等下一次掃描。
        if(e.what()==certificateChanged&&!active&&!recheckWork.valid()&&
           none_of(report.nodes.begin(),report.nodes.end(),[](auto& x){return x.endpoint==selected.endpoint;}))
            recheckWork=async(launch::async,recheck,selected.endpoint,scope.lab,selected.announced);
    }
    refreshSaved();
}
// 自訂名稱寫入稽核紀錄，不會傳給裝置。
void pollRename(){
    if(renameDialog::poll()!=renameDialog::Save)return;
    try{
        if(!canRename(selected))throw runtime_error("Access restricted");
        auto it=devices.find(selected.uuid);
        auto name=renameDialog::text==reportedName?"":renameDialog::text,before=selected.name;
        if((name.empty()?reportedName:name)==before)return;
        renameDevice(selected.uuid,name);
        if(name.empty())customNames.erase(selected.uuid);else customNames[selected.uuid]=name;
        if(it!=devices.end())it->second.alias=name;
        showSummary();
        logPower(0,{selected.uuid,selected.endpoint,it==devices.end()?"":it->second.user},"Rename device",before+" -> "+selected.name);
        lv_label_set_text(note,tr("Device name saved.").c_str());
    }catch(const exception& e){notice(e.what());}
}
// 指示燈與電源使用相同權限，送出前後都寫入稽核。
string checkTarget(const Target&);
future<PowerResult> ledWork;
Target ledTarget;
string ledWanted;
void showLed16(const string&);
void ledSay(const string& text){
    if(detail&&selected.uuid==ledTarget.uuid)lv_label_set_text(note,text.c_str());
    showLed16(text);
}
// 檢查權限與登入後送出，燈號頁與裝置詳情共用。
void sendLed(const Target& t,const string& wanted){
    ledTarget=t;ledWanted=wanted;
    string blocked;
    try{
        blocked=permitted09('p',t.uuid)?checkTarget(t):"Skipped: access denied";
        logPower(0,t,"Indicator LED "+wanted,blocked.empty()?"Dispatching":blocked);
        if(blocked.empty()){
            ledWork=async(launch::async,devices.at(t.uuid).indicate,wanted);
            ledSay(tr("Setting the indicator LED..."));
        }
    }catch(const exception& e){blocked=e.what();}
    if(!blocked.empty())ledSay(ledMessage(blocked));
}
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
        sendLed(Target(ledTarget),wanted);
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
    ledSay(text);
}
// 檢視憑證只完成 TLS 交握，不送出帳號、密碼或 HTTP 請求，也不變更確認紀錄。
future<CertInfo> certWork;
string certEndpoint;
void viewCert(){
    if(pending.valid()||certWork.valid())return;
    certEndpoint=selected.endpoint;
    certWork=async(launch::async,[endpoint=certEndpoint]{return trust::inspect(endpoint);});
    lv_label_set_text(note,tr("Reading the certificate...").c_str());
}
void pollCert(){
    if(!certWork.valid()||certWork.wait_for(chrono::seconds(0))!=future_status::ready)return;
    CertInfo live;
    try{live=certWork.get();}catch(...){}
    // 讀取期間離開或換了裝置時不再顯示。
    if(!detail||selected.endpoint!=certEndpoint)return;
    if(lv_label_get_text(note)==tr("Reading the certificate..."))lv_label_set_text(note,"");
    trustDialog::openView(certEndpoint,live,trust::find(certEndpoint));
}
void openDetail(Node n){
    if(detail) return;
    selected=n;reportedName=n.name;resumeSensors=fromList=toSensors=false;returnPage=0;saveSwitch=nullptr;confirmRemove=false;
    signedCard=nullptr;formOpen=false;
    detail=box(lv_screen_active(),0,0,lv_pct(100),lv_pct(100),0x0a1525,0);
    button(detail,60,40,162,LV_SYMBOL_LEFT "   "+tr("Back"),[](lv_event_t*){closeDetail();},false,false);
    button(detail,1010,40,210,"Sensors & history",[](lv_event_t*){fromList=false;openSensors();},true);
    if(devices.count(n.uuid)&&access09::user.can('c'))
        button(detail,736,40,250,"Configuration",[](lv_event_t*){configure113();});
    certBtn=lv_obj_get_parent(button(detail,474,40,250,"View certificate",[](lv_event_t*){viewCert();}));
    nameLabel=label(detail,60,120,n.name,ink,28);
    lv_label_set_long_mode(nameLabel,LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_size(nameLabel,920,lv_font_get_line_height(lang10::font(28)));
    renameBtn=lv_obj_get_parent(button(detail,1010,112,210,LV_SYMBOL_EDIT "   "+tr("Rename"),[](lv_event_t*){
        if(!pending.valid()&&canRename(selected))renameDialog::open(reportedName,selected.name==reportedName?"":selected.name);
    },false,false));
    trustBtn=lv_obj_get_parent(button(detail,736,112,250,"Remove certificate trust",[](lv_event_t*){
        if(!pending.valid())trustDialog::openRemoval(selected.endpoint,trust::find(selected.endpoint));
    }));
    string source=n.announced?"SSDP + HTTPS":tr("Unknown");
    for(auto& entry:report.nodes)if(entry.uuid==n.uuid&&entry.endpoint==n.endpoint)
        source=entry.announced?"SSDP + HTTPS":"HTTPS";
    label(detail,60,172,n.endpoint+"     /     "+n.uuid+"     /     "+source,muted);
    box(detail,625,230,595,460,panel);
    summary=box(detail,60,230,540,460,panel);
    ledBtn=lv_obj_get_parent(button(detail,322,632,250,"Set indicator LED",[](lv_event_t*){openLed();}));
    showSummary();
    removeBtn=nullptr;
    if(devices.count(n.uuid)) removeBtn=lv_obj_get_parent(button(detail,88,632,215,"Remove from list",[](lv_event_t*){
        if(pending.valid()) return;
        if(installing07(selected.uuid)){lv_label_set_text(note,tr("A firmware update is in progress.").c_str());return;}
        if(!permitted09('m',selected.uuid)||!access09::user.global()){notice("Removal requires global device management");return;}
        bool pinned=!trust::find(selected.endpoint).pin.empty(),admin=access09::user.can('a');
        if(!confirmRemove){confirmRemove=true;lv_label_set_text(note,tr(removalHint(pinned,admin)).c_str());return;}
        try{
            auto uuid=selected.uuid,endpoint=selected.endpoint;
            if(pinned&&admin)sensitive09('a',[uuid,endpoint]{dropDevice(uuid,endpoint,true);});
            else dropDevice(uuid,endpoint,false);
        }catch(const exception& e){
            if(detail)notice(e.what());
            else{status=e.what();draw();}
        }
    }));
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
    note=label(detail,60,708,scope.lab?tr("Simulation only")+"   /   operator   /   "+labCode():tr("Use a trusted BMC only. Saving replaces the same profile and account."),teal);
    signedCard=box(detail,625,230,595,460,panel);
    lv_obj_set_clickable(signedCard,true); // 擋住下方的欄位
    lv_obj_set_hidden(signedCard,true);
    coverForm();
    if(formCovered())lv_label_set_text(note,"");
    else focusLoginField(scope.lab||(!d.profile.empty()&&!d.user.empty())?passwordInput:profileInput);
}
