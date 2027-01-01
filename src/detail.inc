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
lv_obj_t *detail=nullptr,*profileInput,*userInput,*passwordInput,*note,*saveSwitch,*submitBtn,*summary,*listBtn,*nameLabel,*renameBtn,*ledBtn,*powerBtn,*trustBtn,*certBtn,*removeBtn,*configBtn;
lv_obj_t* savedRow=nullptr; // 已存密碼的按鈕，沒有已存密碼時隱藏
lv_group_t* inputs;
future<Device> pending;
void draw();
// 裝置畫面的功能按鈕。page 是功能頁的 section，9 為指示燈，10 為感測器。
struct Feature {int page;char right;const char *icon,*title;};
const Feature features[]={{10,'v',LV_SYMBOL_CHARGE,"Sensors"},{8,'v',LV_SYMBOL_DRIVE,"Inventory"},{0,'p',LV_SYMBOL_POWER,"Power control"},{9,'p',LV_SYMBOL_GPS,"Locator LED"},
    {5,'c',LV_SYMBOL_EDIT,"Configuration"},{7,'k',LV_SYMBOL_KEYBOARD,"Remote console"},{6,'f',LV_SYMBOL_DOWNLOAD,"Firmware"},{4,'v',LV_SYMBOL_BELL,"Events"}};
lv_obj_t* featureBtn[8]={};
void pressFeature(int);
void startFeature(int);
void recent04(lv_obj_t*,int,int,int,int,const string&);
void removeTrust(const string& endpoint);
void navigate11(int);
extern string powerMessage;
bool toSensors=false; // 從監控清單進入登入畫面，登入成功後直接開啟感測器
int nextPage=-1; // 登入成功後要開啟的功能，-1 表示沒有
int returnPage=0; // 從側欄頁面的裝置清單進入登入畫面，關閉後回到該頁。0 表示不是
void showLogin();
#include "monitor.inc"
#include "controller_ui.inc"
#include "rename_ui.inc"
#include "led_ui.inc"
// 已納管裝置使用過的登入設定，供登入畫面的選單挑選。
lv_obj_t* profileMenu=nullptr;
vector<pair<string,string>> profiles17;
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
lv_obj_t* input(int x,int y,const char* title,string value,bool hidden=false,int width=258){
    label(detail,x,y,title,muted);
    auto f=lv_textarea_create(detail);
    lv_textarea_set_one_line(f,true);
    lv_textarea_set_max_length(f,hidden?128:48);
    lv_obj_set_pos(f,x,y+26);lv_obj_set_size(f,width,48);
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
    lv_label_set_text(submitBtn,tr(devices.count(selected.uuid)?"Sign in":"Sign in & manage").c_str());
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
    label(signedCard,32,24,LV_SYMBOL_OK "   "+tr("Signed in"),teal,20);
    label(signedCard,32,80,"Credential profile",muted);label(signedCard,32,104,d.profile,ink,20);
    label(signedCard,310,80,"Username",muted);label(signedCard,310,104,d.user,ink,20);
    recent04(signedCard,32,232,536,6,selected.uuid);
    button(signedCard,32,160,536,"Change account or password",[](lv_event_t*){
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
    lv_obj_set_hidden(removeBtn,it==devices.end());
    // 功能按鈕依序靠左排列，不留空位。
    int x=60;
    for(int i=0;i<8;i++){
        const bool shown=features[i].page==10||(it!=devices.end()&&permitted09(features[i].right,selected.uuid));
        lv_obj_set_hidden(featureBtn[i],!shown);
        if(shown){lv_obj_set_x(featureBtn[i],x);x+=146;}
    }
    // 只有以指紋確認過的端點才能取消。
    lv_obj_set_hidden(trustBtn,!access09::user.can('a')||trust::find(selected.endpoint).pin.empty());
    coverForm();
}
lv_obj_t *savedLabel,*credentialDialog=nullptr;
void notice(const string& text){lv_label_set_text(note,lang10::say(text).c_str());}
string currentProfile(){return lv_textarea_get_text(profileInput);}
string currentUser(){return lv_textarea_get_text(userInput);}
void refreshSaved(){
    lv_obj_set_hidden(savedRow,true);
    if(!access09::user.can('s')){lv_label_set_text(savedLabel,tr("Saved credentials restricted").c_str());return;}
    auto s=savedState(currentProfile(),currentUser());
    lv_obj_set_hidden(savedRow,s!=SavedState::Saved);
    lv_label_set_text(savedLabel,tr(s==SavedState::Saved?"Password saved. Leave blank to use it.":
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
bool queued17(const string&);
// 按下 Esc 時，先關閉展開的選單或對話框，再依返回鍵退一步。
void backDetail(){
    for(auto o:{sensorMenus[0],sensorMenus[1],profileMenu})if(o&&lv_dropdown_is_open(o)){lv_dropdown_close(o);return;}
    if(pending.valid())return;
    if(credentialDialog){lv_obj_delete_async(credentialDialog);credentialDialog=nullptr;return;}
    if(monitor){leaveSensors();return;}
    closeDetail();
}
void signIn(){
    if(queued17(selected.uuid)){notice("This device is already being signed in.");return;}
    // 更新程序仍使用原本的登入，結束後才能重新登入。
    if(installing07(selected.uuid)){lv_label_set_text(note,tr("A firmware update is in progress.").c_str());return;}
    if(saveSwitch && lv_obj_has_state(saveSwitch,LV_STATE_CHECKED) && *lv_textarea_get_text(passwordInput)) reviewPassword(false);
    else submit();
}
// 登入成功後保存裝置並開始取樣，逐台登入與一次登入多台共用。
void adoptLogin(Device& d){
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
}
void pollLogin(){
    if(!pending.valid() || pending.wait_for(chrono::seconds(0))!=future_status::ready) return;
    try{
        auto d=pending.get();
        if(!permitted09('m',d.node.uuid))throw runtime_error("Login access revoked");
        adoptLogin(d);
        formOpen=false;
        showSummary();
        notice("Signed in. Choose a function above to manage this device.");
        // 從裝置清單登入後留在這個畫面。從側欄的功能頁登入則回到該頁。
        if(nextPage>=0){toSensors=false;startFeature(nextPage);}
        else if(toSensors){toSensors=false;fromList=true;openSensors();} // 返回時回到監控清單
        else if(resumeSensors)openSensors();
        else if(returnPage&&returnPage!=4){closeDetail();powerMessage="Signed in";return;}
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
    selected=n;reportedName=n.name;resumeSensors=fromList=toSensors=false;nextPage=-1;returnPage=0;saveSwitch=nullptr;confirmRemove=false;
    signedCard=nullptr;formOpen=false;
    detail=box(lv_screen_active(),0,0,lv_pct(100),lv_pct(100),0x0a1525,0);
    // 上方是名稱，其下是這台裝置的功能，左側登入，右側為控制器資訊與移除。
    button(detail,60,36,162,LV_SYMBOL_LEFT "   "+tr("Back"),[](lv_event_t*){closeDetail();},false,false);
    for(int i=0;i<8;i++){
        auto& f=features[i];
        auto o=featureBtn[i]=box(detail,60,104,138,56,0x203851,8);
        lv_obj_set_clickable(o,true);
        lv_obj_set_style_bg_color(o,lv_color_hex(0x3b8a93),LV_STATE_PRESSED);
        lv_obj_align(label(o,0,0,string(f.icon),teal,20),LV_ALIGN_TOP_MID,0,6);
        lv_obj_align(label(o,0,0,f.title,ink),LV_ALIGN_TOP_MID,0,32);
        lv_obj_add_event_cb(o,[](lv_event_t* e){pressFeature(int(intptr_t(lv_event_get_user_data(e))));},LV_EVENT_CLICKED,reinterpret_cast<void*>(intptr_t(f.page)));
        if(f.page==0)powerBtn=o;
        if(f.page==9)ledBtn=o;
        if(f.page==5)configBtn=o;
    }
    certBtn=lv_obj_get_parent(button(detail,838,36,200,"View certificate",[](lv_event_t*){viewCert();}));
    nameLabel=label(detail,246,28,n.name,ink,28);
    lv_label_set_long_mode(nameLabel,LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_size(nameLabel,580,lv_font_get_line_height(lang10::font(28)));
    renameBtn=lv_obj_get_parent(button(detail,1050,36,170,LV_SYMBOL_EDIT "   "+tr("Rename"),[](lv_event_t*){
        if(!pending.valid()&&canRename(selected))renameDialog::open(reportedName,selected.name==reportedName?"":selected.name);
    },false,false));
    string source=n.announced?"SSDP + HTTPS":"";
    for(auto& entry:report.nodes)if(entry.uuid==n.uuid&&entry.endpoint==n.endpoint)
        source=entry.announced?"SSDP + HTTPS":"HTTPS";
    label(detail,246,70,n.endpoint+"     /     "+n.uuid+(source.empty()?"":"     /     "+source),muted);
    box(detail,60,172,600,518,panel);
    summary=box(detail,680,172,540,518,panel);
    trustBtn=lv_obj_get_parent(button(detail,708,634,250,"Remove certificate trust",[](lv_event_t*){
        if(!pending.valid())trustDialog::openRemoval(selected.endpoint,trust::find(selected.endpoint));
    }));
    removeBtn=lv_obj_get_parent(button(detail,977,634,215,"Remove from list",[](lv_event_t*){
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
    showSummary();
    if(!access09::user.can('m')){
        label(detail,92,196,"Read only   /   Saved sensor history",teal,20);
        passwordInput=input(92,338,"","",true);
        lv_obj_set_hidden(passwordInput,true);
        note=label(detail,60,708,"Device sign-in is restricted for this role.",muted);
        return;
    }
    label(detail,92,196,"Sign in to this device",teal,20);
    Device d=devices.count(n.uuid)?devices.at(n.uuid):Device{};
    profileMenu=nullptr;
    profiles17.clear();
    for(auto& item:devices)if(!item.second.user.empty())profiles17.emplace_back(item.second.profile,item.second.user);
    sort(profiles17.begin(),profiles17.end());
    profiles17.erase(unique(profiles17.begin(),profiles17.end()),profiles17.end());
    if(!profiles17.empty()){
        auto o=profileMenu=lv_dropdown_create(detail);
        lv_obj_set_pos(o,428,188);lv_obj_set_size(o,200,40);
        dash11::style112(o);
        if(auto list=lv_dropdown_get_list(o))lv_obj_set_style_text_font(list,lang10::font(14),0);
        string options=tr("Choose profile");
        for(auto& [profile,user]:profiles17)options+="\n"+profile+" / "+user;
        for(char& c:options)if(static_cast<unsigned char>(c)<32&&c!='\n')c=' ';
        lv_dropdown_set_options(o,options.c_str());
        lv_obj_add_event_cb(o,[](lv_event_t* e){
            auto o=static_cast<lv_obj_t*>(lv_event_get_current_target(e));
            auto n=lv_dropdown_get_selected(o);
            lv_dropdown_set_selected(o,0); // 恢復成提示文字，同一項可以再選一次
            if(pending.valid()||!n||n>profiles17.size())return;
            lv_textarea_set_text(profileInput,profiles17[n-1].first.c_str());
            lv_textarea_set_text(userInput,profiles17[n-1].second.c_str());
            lv_textarea_set_text(passwordInput,"");
            resetSave();
        },LV_EVENT_VALUE_CHANGED,nullptr);
        lv_obj_add_event_cb(o,[](lv_event_t*){profileMenu=nullptr;},LV_EVENT_DELETE,nullptr);
    }
    profileInput=input(92,244,"Profile name",d.profile.empty()?(scope.lab?"Lab":""):d.profile);
    userInput=input(370,244,"Username",d.user.empty() && scope.lab?"operator":d.user);
    passwordInput=input(92,338,"Password","",true,536);
    saveSwitch=passwordSwitch(detail,92,456,access09::user.can('s'));
    submitBtn=button(detail,92,508,536,devices.count(n.uuid)?"Sign in":"Sign in & manage",[](lv_event_t*){signIn();},true);
    lv_obj_set_height(lv_obj_get_parent(submitBtn),48);lv_obj_center(submitBtn);
    savedLabel=label(detail,92,422,"",muted);
    savedRow=box(detail,92,580,536,96,panel,0);
    box(savedRow,0,0,536,1,0x203851,0);
    label(savedRow,0,16,"Saved password",muted);
    button(savedRow,0,44,258,"Update password",[](lv_event_t*){reviewPassword(false);});
    button(savedRow,278,44,258,"Forget password",[](lv_event_t*){reviewPassword(true);});
    for(auto f:{profileInput,userInput})
        lv_obj_add_event_cb(f,[](lv_event_t*){
            resetSave();lv_textarea_set_text(passwordInput,"");refreshSaved();
        },LV_EVENT_VALUE_CHANGED,nullptr);
    refreshSaved();
    note=label(detail,60,708,scope.lab?tr("Simulation only")+"   /   operator   /   "+labCode():tr("Use a trusted BMC only. Saving replaces the same profile and account."),teal);
    signedCard=box(detail,60,172,600,518,panel);
    lv_obj_set_clickable(signedCard,true); // 擋住下方的欄位
    lv_obj_set_hidden(signedCard,true);
    coverForm();
    if(formCovered())lv_label_set_text(note,"");
    else focusLoginField(scope.lab||(!d.profile.empty()&&!d.user.empty())?passwordInput:profileInput);
}
