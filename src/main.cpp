#include "preferences.h"
#include <deque>
#include <list>
#include <set>
#include <iomanip>
#include <sstream>
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <lvgl.h>
#include "language.h"
#include "open_external.h"
#include "build_info.h"
using lang10::tr;
extern "C" const char* OpenSSL_version(int);
#include "manage.h"
#include "access.h"
#include "cJSON.h"
#include <atomic>
#include <future>
#include <memory>
#include <thread>
#include <mutex>
#include <filesystem>
#include <fstream>
#include <ctime>
#include <iostream>
#include <algorithm>
using namespace std;

namespace {
Scope scope;
// 啟動時核准的範圍。畫面上改掃描範圍時不放寬改寫 BMC 位址的限制。
Scope launchScope;
string labCode(){
    auto value=SDL_getenv("BMC_LAB_ONETIME");
    return scope.lab && value ? value : "";
}
// 未指定範圍時探索的管理網段。模擬器需以 --lab 指定。
string rangeName=prefs::builtinRange;
bool rangeFixed=false; // 啟動參數指定了範圍，本次執行不改用設定頁的預設值
bool rangeOK(string& text){
    try{typedScope(text);return true;}catch(const invalid_argument&){return false;}
}
void useRange(string text){scope=typedScope(text);rangeName=text;}
atomic_bool cancelFlag{false};
future<Report> job;
bool rescan=false; // 取消目前的掃描後，以新範圍重新開始
Report report;
future<Report> recheckWork; // 取消確認或登入時發現憑證不符後，重新檢查該端點
bool active=false, finished=false;
int page=0, filterMode=0;
string status="Ready";
lv_obj_t *tableBox,*statusLabel,*actionLabel,*pager,*filterLabel;
#include "widgets.inc"
#include "contrast_test.inc"
#include "trust_ui.inc"
#include "ime_ui.inc"
int ssdp(const Report& r){
    return count_if(r.nodes.begin(),r.nodes.end(),[](auto& n){return n.announced;});
}
string local09,restoreName09,exportDir;
function<void()> deferred09;
void sensitive09(char right,function<void()> fn){
    access09::require(right);
    if(access09::user.verifier=="-"){fn();return;}
    if(deferred09)throw runtime_error("Finish the pending verification");
    deferred09=[fn,right]{access09::require(right);fn();};
}
string save09(bool daily){
    string name=scope.lab?"lab-":"devices-";
    name+=daily?"daily-"+to_string(time(nullptr)/86400):"manual-"+to_string(time(nullptr));
    name+=".sqlite";
    auto file=exportDir+name;
    if(daily&&filesystem::exists(filesystem::u8path(file)))return name;
    snapshot09(file);
    return name;
}
bool permitted09(char right,const string& uuid){
    try{access09::require(right);}catch(...){return false;}
    if(access09::user.global())return true;
    try{
        auto current=getGroups();
        return current.count(uuid)&&access09::user.covers(current.at(uuid).group);
    }catch(...){return false;}
}
void sensorEvents05(const string&,const Samples&,const Samples&,long long);
string time11(long long);
#include "detail.inc"
#include "dispatch.inc"
void openAbout10(bool language=false);
#include "power_ui.inc"
#include "about.inc"
#include "settings.inc"
#include "config_entry.inc"
void openSettings113();
void discovery11();
bool canRange11();
string scan11(string text);
bool lab11(){return scope.lab;}
int needSignIn11(const vector<string>& ids); // 選取的裝置中可以登入的台數
void signIn11(const vector<string>& ids);
bool canBatch11(){return access09::user.can('p');}
bool canPick11(){return canBatch11()||(access09::user.can('m')&&access09::user.can('s'));}
void batch11(const vector<string>& ids){
    if(ids.empty()||!access09::user.can('p')||!access09::unchanged())return;
    vector<Target> targets;
    for(auto& id:ids){
        auto it=devices.find(id);
        if(it==devices.end()||!permitted09('p',id))return;
        targets.push_back({id,it->second.node.endpoint,it->second.user});
    }
    draft=Schedule{};mode04=0;when04.clear();
    draft.targets=move(targets);
    openPower();
}
// 沒有對應權限時，側欄不列出該項目。
bool canOpen11(int j){return j==14?canSchedule04():j==12?access09::user.can('a'):j==13?access09::user.can('c'):true;}
// 側欄頁面目前開啟的項目，沒有時為 -1。
int page11(){
    const int items[]={5,3,14,12,8,13,6,7,15,16}; // 依 section 排列
    return paged04()?items[section]:-1;
}
// 設定與關於視窗關閉後回到原頁，其他項目先關閉目前的頁面。
// 寫入裝置設定或模擬器依序更新韌體時不能離開。讀取設定時可以離開。
bool busy11(){
    if(work06.valid()&&audit06){
        powerMessage="Wait for the settings request to finish before leaving this page.";powerDirty=true;
        return true;
    }
    if(remotePanel.work.valid()||support08.write.valid()){
        powerMessage="Wait for the remote request to finish before leaving this page.";powerDirty=true;
        return true;
    }
    if(update07.id){
        powerMessage="Wait for the firmware updates to finish before leaving this page.";powerDirty=true;
        return true;
    }
    return false;
}
bool leavePage11(int j){
    if(!powerPanel)return true;
    if(busy11())return false;
    if(j==9||j==10){editing=nullptr;powerDirty=true;return true;}
    update07=FirmwareJob{};closePower04();
    return true;
}
bool covered11(){return detail||settings::overlay||about10;}
void navigate11(int j){
    if(j==10){openAbout10();return;}
    if(j==9){openSettings113();return;}
    openPower();
    if((j==5||j==14)&&runs.empty())powerMessage.clear(); // 不沿用其他頁面的訊息
    if(j==3)navigate04(1);
    if(j==6)navigate04(6);
    if(j==7){
        remotePanel=RemotePanel{};leaveSupport08();navigate04(7);
        powerMessage=scope.lab?"Choose a signed-in device.":"Choose a device.";
    }
    if(j==8)navigate04(4);
    if(j==14)navigate04(2);
    if(j==15||j==16){navigate04(j-7);if(runs.empty())powerMessage.clear();}
    if(j==12)navigate04(3);
    if(j==13)open06();
}
// list 表示從儀表板、已納管裝置或監控的清單開啟。
void detail11(Node n,bool history,bool list=false){
    auto it=devices.find(n.uuid);
    bool ask=list&&it!=devices.end()&&permitted09('m',n.uuid)&&checkTarget({n.uuid,it->second.node.endpoint,it->second.user})=="Skipped: sign in required";
    openDetail(n);
    if(ask){returnPage=4;toSensors=history;return;} // 登入成功或返回後回到清單，監控則先開啟感測器
    fromList=history;
    if(history)openSensors();
}
void certificate11(const string& endpoint){
    for(auto& issue:report.issues)if(issue.endpoint==endpoint){
        trustDialog::open(issue,access09::user.can('a'));return;
    }
}
bool canScan11(){return access09::user.can('d');}
bool saved11(const string& id){return devices.count(id);}
string name11(const Node& n){
    return shownName(n);
}
string localIp;
string localIp11(){return localIp;}
string scopeName11(){return access09::user.role+" / "+access09::user.scope;}
string time11(long long t){
    time_t stamp=t/1000;
    if(!prefs::saved[prefs::Clock])return dateText(stamp);
    char b[64];strftime(b,sizeof(b),"%Y-%m-%d %I:%M:%S %p",localtime(&stamp));return b;
}
namespace dash11 {struct Summary;vector<Summary> snapshot11();}
LogRows alerts111(){return recentAlerts111();}
long long trendDeadline112=0;
Trend112 online112(){
    static Trend112 cache;
    auto& until=trendDeadline112;
    auto now=nowMs();
    if(now>=until||until-now>10000){
        until=now+10000;cache.fill(-1);cache=trend112(now);
    }
    return cache;
}
#include "dashboard.inc"
#include "batch_login.inc"
#include "text_test.inc"
vector<dash11::Summary> dash11::snapshot11(){
    vector<Summary> result;
    for(auto& [id,d]:devices){
        if(!access09::user.allows('v',groups.count(id)?groups.at(id).group:""))continue;
        auto& stream=streams[id];
        auto node=d.node;node.name=displayName(d);
        result.push_back(summarize(node,d.firmware,lastPower.count(id)?lastPower.at(id):"",
            d.sample&&stream.error.empty(),stream.offline,d.health,stream.latest,stream.sampled));
        auto status=checkTarget({id,d.node.endpoint,d.user});
        result.back().state=status.empty()?"Ready":status;
        result.back().account=d.user;
        result.back().signIn=status=="Skipped: sign in required"&&permitted09('m',id);
        if(groups.count(id)){result.back().group=groups.at(id).group;result.back().tags=groups.at(id).tags;}
    }
    return result;
}
void draw(){
    // 滑鼠按住時不重建清單，否則登入按鈕或該列被換掉，放開後收不到點擊。放開後由主迴圈補畫。
    if(pointerDown04()){dash11::update112=true;return;}
    dash11::render();
}
lv_obj_t* rail11(){return dash11::rail;}
int railWidth11(){return dash11::folded?76:220;}
// 網路或掃描範圍可能隨時變更，每 5 秒重新查詢，範圍改變時立即查詢。
void pollIp(){
    static unsigned asked=0;
    static Uint32 due=0;
    unsigned target=scope.lab?0x7f000001:scope.first;
    if(target==asked&&!SDL_TICKS_PASSED(SDL_GetTicks(),due))return;
    asked=target;due=SDL_GetTicks()+5000;
    auto now=localAddress(target);
    if(now!=localIp){localIp=now;dash11::showIp();}
}
void tickClock(){
    static time_t shown=0;
    auto now=time(nullptr);
    if(now!=shown)dash11::showClock(shown=now);
}
// 依目前開啟的畫面顯示或隱藏側欄與主畫面。
void arrange11(){
    if(!powerPanel)listBar::events=false;
    bool cover=detail||powerPanel,full=detail||(powerPanel&&raised04);
    if(!cover&&lv_obj_is_hidden(dash11::area))draw();
    if(full!=lv_obj_is_hidden(dash11::rail))lv_obj_set_hidden(dash11::rail,full);
    if(cover!=lv_obj_is_hidden(dash11::area))lv_obj_set_hidden(dash11::area,cover);
    if(dash11::painted!=dash11::currentNav())dash11::paintNav();
}
void begin(){
    if(!access09::user.can('d')||!access09::unchanged()){
        managedOnly=true;status="Discovery restricted   /   Saved devices only";draw();return;
    }
    cancelFlag=false;
    active=true;
    status="Discovery in progress";
    if(access09::user.global())job=async(launch::async,discover,scope,ref(cancelFlag));
    else{
        vector<Node> allowed;
        for(auto& item:devices){
            auto& n=item.second.node;
            if(inScope(n)&&permitted09('d',n.uuid))allowed.push_back(n);
        }
        job=async(launch::async,[allowed]{
            Report r;
            for(auto& n:allowed){
                if(cancelFlag)break;
                if(verifyRoot(n,scope.lab))r.nodes.push_back(n);
            }
            return r;
        });
    }
    draw();
}
// 先以確認過的公鑰試連，確定是 Redfish 服務才儲存。
CertIssue trusting;
future<pair<bool,Node>> trustWork;
bool checkingTrust(){return trustWork.valid()||recheckWork.valid();}
// 名稱是對確認過的裝置所取，取消確認後恢復為 BMC 回報的名稱。
void clearName(const Node& node,const string& account){
    auto before=shownName(node);
    forgetName(node.uuid);customNames.erase(node.uuid);
    auto it=devices.find(node.uuid);
    if(it!=devices.end())it->second.alias.clear();
    if(before!=node.name)logPower(0,{node.uuid,node.endpoint,account},"Rename device",before+" -> "+node.name);
}
// 刪除確認紀錄與自訂名稱，並結束該端點的登入。其他裝置紀錄保留，下次登入前要重新通過憑證驗證。
void removeTrust(const string& endpoint){
    if(active||checkingTrust())throw runtime_error(tr("Wait for discovery to finish"));
    if(pending.valid()||!signing17.jobs.empty()||ledWork.valid()||powerWork.valid()||work06.valid()||remotePanel.work.valid()||
       install07.task.valid()||support07.task.valid()||hardware15.task.valid()||support08.task.valid()||support08.write.valid()||update07.id)throw runtime_error(tr("Wait for other work to finish"));
    auto old=trust::find(endpoint);
    if(old.pin.empty())return;
    for(auto& [id,d]:devices)if(d.node.endpoint==endpoint)clearName(d.node,d.user);
    for(auto& n:report.nodes)if(n.endpoint==endpoint&&!devices.count(n.uuid))clearName(n,"");
    // 詳情頁開啟後，重新掃描的結果可能已不含這台裝置。
    if(detail&&selected.endpoint==endpoint&&customNames.count(selected.uuid)){
        auto node=selected;node.name=reportedName;clearName(node,"");
    }
    trust::forget(endpoint);
    Target target{"",endpoint,""};
    for(auto& [id,d]:devices)if(d.node.endpoint==endpoint){
        target={id,endpoint,d.user};
        if(d.sample)logSampling(id,"Stopped: Certificate trust removed");
        endSession(d);
    }
    // 憑證已變更的端點不再有先前的指紋，立即改為待確認。
    for(auto& c:report.issues)if(c.endpoint==endpoint)c.previous.clear();
    auto& nodes=report.nodes;
    auto it=find_if(nodes.begin(),nodes.end(),[&](auto& n){return n.endpoint==endpoint;});
    if(it!=nodes.end()){
        if(target.uuid.empty())target.uuid=it->uuid;
        bool announced=it->announced;nodes.erase(it);
        recheckWork=async(launch::async,recheck,endpoint,scope.lab,announced);
    }
    status="Certificate trust removed.";
    powerDirty=true;
    // 詳情頁的操作都需要重新確認憑證，直接回到前一頁。
    if(detail)closeDetail();else draw();
    logPower(0,target,"Remove certificate trust","Removed: "+old.fingerprint);
}
void pollRecheck(){
    if(!recheckWork.valid()||recheckWork.wait_for(chrono::seconds(0))!=future_status::ready)return;
    try{
        auto result=recheckWork.get();
        for(auto& n:result.nodes){
            if(any_of(report.nodes.begin(),report.nodes.end(),[&](auto& x){return x.uuid==n.uuid;}))report.conflicts++;
            else report.nodes.push_back(n);
        }
        for(auto& c:result.issues)report.issues.push_back(c);
        report.failed+=result.failed;
    }catch(const exception& e){status=e.what();}
    if(detail)showSummary();
    powerDirty=true;draw();
}
void pollTrust(){
    pollRecheck();
    if(trustDialog::poll()==trustDialog::Confirm)try{
        auto issue=trustDialog::issue;
        if(trustDialog::removing){
            sensitive09('a',[issue]{removeTrust(issue.endpoint);});
            return;
        }
        if(active||checkingTrust())throw runtime_error("Wait for discovery to finish");
        sensitive09('a',[issue]{
            trusting=issue;status="Checking the confirmed certificate";
            trustWork=async(launch::async,[issue]{Node n;bool ok=probeCertificate(issue,n);return make_pair(ok,n);});
            draw();
        });
    }catch(const exception& e){
        status=e.what();draw();
        if(detail)notice(e.what());
    }
    if(!trustWork.valid()||trustWork.wait_for(chrono::seconds(0))!=future_status::ready)return;
    try{
        auto [ok,node]=trustWork.get();
        if(!ok)throw runtime_error("No Redfish service with this certificate. Nothing was saved.");
        access09::require('a');
        trust::remember(trusting.endpoint,trusting.cert);
        logPower(0,{node.uuid,node.endpoint,""},"Trust certificate","Confirmed: "+trusting.cert.fingerprint);
        auto& list=report.issues;
        auto it=find_if(list.begin(),list.end(),[](auto& c){return c.endpoint==trusting.endpoint;});
        if(it!=list.end()){list.erase(it);report.failed--;}
        status="Certificate confirmed";
        if(any_of(report.nodes.begin(),report.nodes.end(),[&](auto& n){return n.uuid==node.uuid;})){
            report.conflicts++;status="Duplicate device identity";
        }else report.nodes.push_back(node);
    }catch(const exception& e){status=e.what();}
    draw();
}
void discovery11(){
    if(checkingTrust())return;
    rescan=false;
    if(!active)begin();
    else{cancelFlag=true;status="Cancelling...";draw();}
}
void restart(){
    if(!active){begin();return;}
    rescan=cancelFlag=true;status="Cancelling...";draw();
}
// 群組受限的帳號只能確認已納管裝置，沿用啟動時的範圍。
bool canRange11(){return !scope.lab&&access09::user.global()&&access09::user.can('d');}
// 回傳錯誤訊息，空白表示已開始掃描。只影響本次執行。
string scan11(string text){
    if(!canRange11())return "Discovery restricted   /   Saved devices only";
    if(checkingTrust())return "Wait for discovery to finish";
    if(!rangeOK(text))return "Enter one IPv4 address or a range from /24 to /32";
    useRange(text);
    restart();
    return "";
}
void ui(){dash11::create();}
// 攔截視窗關閉，等待背景工作結束後才釋放資源。
atomic_bool quitting{false},wantExit{false},minimized113{false},canExit113{false};
atomic<Uint32> activity113{0};
atomic<int> wheelTurns{0};
// 過濾器可能在其他執行緒觸發，文字事件交給主迴圈處理。
mutex keyMutex;
vector<SDL_Event> keystrokes;
int SDLCALL onEvent(void*,SDL_Event* event){
    if(event->type==SDL_WINDOWEVENT&&event->window.event==SDL_WINDOWEVENT_MINIMIZED)minimized113=true;
    if(event->type==SDL_KEYDOWN||event->type==SDL_MOUSEMOTION||event->type==SDL_MOUSEBUTTONDOWN||event->type==SDL_MOUSEWHEEL)
        activity113=SDL_GetTicks();
    if(event->type==SDL_MOUSEWHEEL){wheelTurns+=event->wheel.y;return 0;}
    if(event->type==SDL_TEXTINPUT || event->type==SDL_KEYDOWN){
        lock_guard<mutex> guard(keyMutex);
        if(keystrokes.size()<256) keystrokes.push_back(*event);
        return 0;
    }
    if(event->type==SDL_QUIT || (event->type==SDL_WINDOWEVENT && event->window.event==SDL_WINDOWEVENT_CLOSE)){
        if(canExit113)wantExit=true;else quitting=true;
        return 0;
    }
    return 1;
}
string data09(bool smoke){
    if(smoke)return "";
    if(auto custom=SDL_getenv("BMC_DATA_DIR")){
        if(!*custom)throw runtime_error("Empty data path");
        return string(custom)+"/";
    }
    auto path=SDL_GetPrefPath("LVGL","BMCManager");
    if(!path)throw runtime_error("No data directory");
    string result(path);SDL_free(path);return result;
}
bool password09(const access09::Grant& g){
    auto overlay=box(lv_screen_active(),0,0,lv_pct(100),lv_pct(100),0x0a1525,0);
    lv_obj_set_size(overlay,lv_pct(100),lv_pct(100));
    lv_obj_set_clickable(overlay,true);
    auto card=box(overlay,344,210,592,350,panel);
    label(card,42,38,"BMC Manager   /   Local sign-in",teal,20);
    label(card,42,94,g.principal,ink);
    auto field=lv_textarea_create(card);
    lv_obj_set_pos(field,42,132);lv_obj_set_size(field,505,52);
    lv_textarea_set_one_line(field,true);lv_textarea_set_password_mode(field,true);
    lv_textarea_set_max_length(field,128);
    label(card,42,220,"Enter to verify     /     Esc to cancel",muted);
    bool done=false,ok=false;
    while(!quitting&&!wantExit&&!done){
        allowIme(false);
        lv_timer_handler();
        vector<SDL_Event> events;
        {lock_guard<mutex> guard(keyMutex);events.swap(keystrokes);}
        for(auto& e:events){
            if(e.type==SDL_KEYDOWN&&e.key.keysym.sym==SDLK_ESCAPE){done=true;break;}
            if(loginKey(field,e)){
                ok=access09::verify(lv_textarea_get_text(field),g.verifier);
                done=true;break;
            }
        }
        SDL_Delay(8);
    }
    lv_textarea_set_text(field,"");lv_obj_delete(overlay);
    {lock_guard<mutex> guard(keyMutex);keystrokes.clear();}
    return ok;
}
#include "settings_runtime.inc"
int runGui(bool smoke){
    SDL_SetMainReady();
    // 組字由程式顯示，選字清單交給系統輸入法；未設定時 SDL 會隱藏清單。
    SDL_SetHint(SDL_HINT_IME_SHOW_UI,"1");
    lv_init();
    auto disp=lv_sdl_window_create(smoke?1280:1440,smoke?800:900);
    if(!disp) return 3;
    lv_sdl_window_set_title(disp,"BMC Manager");
    lv_sdl_window_set_resizeable(disp,true);
    auto window=lv_sdl_window_get_window(disp);
    if(!window) return 3;
    SDL_SetWindowMinimumSize(window,1280,800);
    about::setWindowIcon(window);
    SDL_SetEventFilter(onEvent,nullptr);
    lv_sdl_mouse_create();
    inputs=lv_group_create();

    bindNotificationWindow(SDL_GetWindowID(window));
    SDL_StartTextInput();
    auto dir=data09(smoke);
    lang10::init(dir,smoke);
    try{
        access09::initialize(dir);
        auto g=access09::lookup(access09::policy,local09.empty()?access09::osIdentity():"local:"+local09);
        if(!local09.empty()&&!password09(g))throw runtime_error("Sign-in failed");
        if(smoke&&(!g.global()||g.role!="Administrator"))throw runtime_error("Test access denied");
        access09::user=g;
    }catch(const exception& e){
        if(!smoke&&!quitting)SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"BMC Manager",tr(e.what()).c_str(),window);
        return 12;
    }
    testing=smoke;exportDir=dir;
    trust::open(dir);
    initSettings113(window);
    launchScope=scope;
    string dbPath=dir+(powerTestMode?"power.sqlite":scope.lab?"lab.sqlite":"devices.sqlite");
    bool existing=filesystem::exists(filesystem::u8path(dbPath));
    try{
        if(!restoreName09.empty()){
            access09::require('a');
            if(smoke||existing||!regex_match(restoreName09,regex(string(scope.lab?"lab-":"devices-")+R"((daily|manual)-[0-9]+\.sqlite)")))
                throw runtime_error("Restore needs a matching snapshot and no existing inventory. Preserve your original first.");
        }
        if(!restoreName09.empty()){
            auto staging=dbPath+".restore-"+to_string(time(nullptr));
            if(filesystem::exists(filesystem::u8path(staging)))throw runtime_error("Restore staging path already exists");
            openInventory(staging,scope.lab);
            restore09(dir+restoreName09);
            closeInventory();
            filesystem::copy_file(filesystem::u8path(staging),filesystem::u8path(dbPath));
            filesystem::remove(filesystem::u8path(staging));
        }
        openInventory(dbPath,scope.lab);
        if(existing&&!smoke&&prefs::saved[prefs::Backup]&&access09::user.can('a'))save09(true);
    }catch(const exception& e){
        if(!smoke)SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"BMC Manager",tr(e.what()).c_str(),window);
        return 13;
    }
    devices=loadDevices();customNames=loadNames();initPower();
    if(!access09::user.global()){
        for(auto it=devices.begin();it!=devices.end();){
            if(!groups.count(it->first)||!access09::user.covers(groups.at(it->first).group))it=devices.erase(it);
            else ++it;
        }
    }
    if(smoke) cout<<"restored="<<devices.size()<<endl;
    if(smoke)dash11::view=dash11::Scan;
    ui(); if(smoke||prefs::saved[prefs::AutoScan])begin();
    activity113=SDL_GetTicks();canExit113=!smoke;busy113=holdExit07;
    int phase=0; Uint32 next=0;
    while(!quitting){
        vector<SDL_Event> current;
        bool chinese=!exitDialog::shade&&!trustDialog::shade&&!about10&&!settings::overlay&&
            (renameDialog::shade||(!detail&&(powerPanel?freeText04(editing):
            dash11::field112()&&dash11::typing112)));
        allowIme(chinese);
        auto composing=chinese?imeComposition():"";
        if(composing!=imeText){imeText=composing;if(powerPanel)powerDirty=true;}
        imeView::update(!chinese?nullptr:renameDialog::shade?renameDialog::field:powerPanel?nullptr:dash11::field112(),imeText);
        if(chinese&&powerPanel&&!renameDialog::shade){
            lv_area_t at;lv_obj_get_coords(host04,&at);
            imeView::place(at.x1+26,at.y1+104,40);
        }
        SDL_PumpEvents();
        {
            lock_guard<mutex> guard(keyMutex);
            current.swap(keystrokes);
        }
        // Process pointer focus before routing credentials. Discard input if the destination changed.
        // 帳號視窗的欄位同樣先處理滑鼠，密碼才會進入正確的欄位。
        if(!current.empty()&&accountDialog::shade&&!exitDialog::shade){
            auto before=accountDialog::shade,focused=lv_group_get_focused(accountDialog::fields);
            lv_timer_handler();
            if(before!=accountDialog::shade||focused!=lv_group_get_focused(accountDialog::fields))current.clear();
        }
        if(!current.empty()&&detail&&!exitDialog::shade){
            auto previous=detail;
            auto popup=monitor;
            auto review=credentialDialog;
            auto naming=renameDialog::shade,lighting=ledDialog::shade;
            auto panelBefore=powerPanel;
            lv_timer_handler();
            if(previous!=detail||popup!=monitor||review!=credentialDialog||naming!=renameDialog::shade||lighting!=ledDialog::shade||panelBefore!=powerPanel)current.clear();
        }
        if(detail&&!SDL_IsTextInputActive()&&SDL_GetKeyboardFocus()==window)SDL_StartTextInput();
        for(auto& ev:current){
            if(exitDialog::shade){exitDialog::key(ev);continue;}
            if(wantExit||about10)continue;
            if(settings::overlay){settings::key(ev);continue;}
            if(trustDialog::shade){trustDialog::key(ev);continue;}
            if(renameDialog::shade){renameDialog::key(ev);continue;}
            if(ledDialog::shade){ledDialog::key(ev);continue;}
            if(accountDialog::shade){accountDialog::key(ev);continue;}
            if(powerPanel){powerKey(ev);continue;}
            if(!detail){dash11::key112(ev);continue;}
            if(ev.type==SDL_KEYDOWN&&ev.key.keysym.sym==SDLK_ESCAPE){if(!ev.key.repeat)backDetail();continue;}
            if(monitor || credentialDialog || pending.valid() || !access09::user.can('m')||formCovered()) continue;
            auto field=lv_group_get_focused(inputs);
            if(!field) continue;
            if(loginKey(field,ev))signIn();
        }
        static Uint32 nextPolicy=0;
        if(SDL_TICKS_PASSED(SDL_GetTicks(),nextPolicy)){
            nextPolicy=SDL_GetTicks()+1000;
            try{
                if(!access09::unchanged()||(!access09::user.global()&&scopeChanged09())){quitting=true;break;}
            }catch(...){quitting=true;break;}
        }
        lv_timer_handler();
        if(quitting)break;
        if(!smoke)tickSettings113(window);
        if(dash11::update112)draw();
        if(quitting)break;
        if(deferred09){
            auto action=move(deferred09);deferred09={};
            {lock_guard<mutex> guard(keyMutex);keystrokes.clear();}
            try{
                if(!password09(access09::user))throw runtime_error("Verification cancelled or failed");
                action();
            }catch(const exception& e){
                if(settings::overlay)settings::feedback(e.what());
                else if(powerPanel)powerMessage=e.what();
                else if(detail)notice(e.what());
                else{status=e.what();draw();}
            }
            powerDirty=true;
        }
        arrange11();
        pollTrust();pollLogin();poll17();pollRename();pollLed();pollCert();pollAccount06();pollIp();tickClock();pollOpen10();
        int turns=wheelTurns.exchange(0);
        bool deviceList=dash11::listTrack&&!dash11::menuOpen()&&!detail&&!powerPanel&&!settings::overlay&&!about10&&!trustDialog::shade;
        bool eventList=(listBar::events||groupBar::events)&&powerPanel&&!menuOpen05()&&openedEvent.empty()&&!clearOpen05()&&!about10&&!trustDialog::shade&&!settings::overlay;
        const bool sensorMenu=sensorMenuOpen();
        if(turns&&powerPanel&&menuOpen05())scrollMenu05(turns);
        else if(turns&&!powerPanel&&!detail&&dash11::menuOpen())dash11::scrollMenu(turns);
        if(turns&&about10&&!exitDialog::shade&&!trustDialog::shade)about::wheelBom(turns);
        if(turns&&eventList&&!exitDialog::shade&&!groupBar::held&&overGroups04())groupBar::move(groupBar::top-turns);
        else if(turns&&((monitor&&rowBox&&!sensorMenu)||deviceList||(eventList&&listBar::events))&&!exitDialog::shade&&!listBar::held)
            listBar::move(listBar::top-turns*(deviceList&&dash11::view==dash11::Home?1:3)); // 儀表板只顯示 3 台，一次捲一台
        pollStreams();tickFeeds();tickPower();
        if(dash11::view==dash11::Home&&nowMs()>=trendDeadline112)summaryDirty111=true;
        static long long bucket112=nowMs()/slot112;
        if(bucket112!=nowMs()/slot112){bucket112=nowMs()/slot112;summaryDirty111=true;}
        if(summaryDirty111&&!powerPanel&&!detail){
            summaryDirty111=false;
            if(dash11::view!=dash11::Scan)draw();
        }
        if(active && job.wait_for(chrono::milliseconds(0))==future_status::ready){
            auto result=job.get();
            active=false;
            if(!cancelFlag){
                if(!access09::user.global()){
                    auto& nodes=result.nodes;
                    nodes.erase(remove_if(nodes.begin(),nodes.end(),[](const Node& n){
                        return !devices.count(n.uuid)||devices.at(n.uuid).node.endpoint!=n.endpoint;
                    }),nodes.end());
                    result.failed=result.conflicts=0;
                }
                report=move(result);
                status="Complete  /  "+to_string(report.failed)+" unverified  /  "+
                    to_string(report.conflicts)+" conflicts"+(report.error.empty()?"":"   "+report.error);
            }else status="Cancelled  /  Previous results retained";
            if(rescan){rescan=false;begin();}
            else{draw();finished=true;next=SDL_GetTicks()+300000;}
        }
        if(smoke && finished){
            if(powerTestMode){
#include "power_test.inc"
            }
            auto click=[](lv_obj_t* t){lv_obj_send_event(lv_obj_get_parent(t),LV_EVENT_CLICKED,nullptr);};
            auto rename=[](const string& name){
                lv_obj_send_event(renameBtn,LV_EVENT_CLICKED,nullptr);
                if(!renameDialog::shade)return false;
                SDL_Event event{};
                event.type=SDL_KEYDOWN;event.key.keysym.sym=SDLK_a;event.key.keysym.mod=KMOD_CTRL;
                renameDialog::key(event);
                event={};event.type=SDL_TEXTINPUT;SDL_strlcpy(event.text.text,name.c_str(),sizeof event.text.text);
                if(!name.empty())renameDialog::key(event);
                event={};event.type=SDL_KEYDOWN;event.key.keysym.sym=SDLK_RETURN;
                renameDialog::key(event);pollRename();
                return !renameDialog::shade;
            };
            if(phase==0){
                if(scope.lab&&string(lv_label_get_text(dash11::ipText))!="127.0.0.1")return 243;
                click(filterLabel);
                if(lv_obj_get_child_count(tableBox)!=8) return 4;
                click(filterLabel);
                if(lv_obj_get_child_count(tableBox)!=2) return 5;
                click(filterLabel);
                click(actionLabel);
                click(actionLabel);
                phase++;
                finished=false;
                continue;
            }
            if(phase==1){
                if(report.nodes.size()!=10 || !cancelFlag) return 6;
                click(actionLabel);
                restart(); // 掃描中改範圍：取消後要自動重掃
                if(!rescan||!cancelFlag)return 6;
                phase++;
                finished=false;
                continue;
            }
            if(scope.lab && phase==2){
                if(cancelFlag||rescan||report.nodes.size()!=10)return 6;
                lv_obj_send_event(lv_obj_get_child(tableBox,0),LV_EVENT_CLICKED,nullptr);
                if(!detail) return 11;
                if(!devices.count(selected.uuid)){
                    // 尚未納管也能命名，清單顯示自訂名稱，探索結果保留回報的名稱。
                    const string wanted=u8"待上架 01";
                    auto node=report.nodes.front();
                    if(lv_obj_is_hidden(renameBtn)||selected.uuid!=node.uuid||!rename(wanted))return 232;
                    if(lv_label_get_text(nameLabel)!=wanted||name11(node)!=wanted||report.nodes.front().name==wanted||
                       loadNames()!=customNames||customNames.size()!=1||!loadDevices().empty()||
                       lv_label_get_text(note)!=tr("Device name saved."))return 233;
                    closeDetail();
                    if(lv_label_get_text(lv_obj_get_child(lv_obj_get_child(tableBox,0),0))!=wanted)return 234;
                    if(SDL_getenv("BMC_CAPTURE")){
                        lv_refr_now(disp);
                        auto surface=SDL_CreateRGBSurfaceWithFormat(0,1280,800,32,SDL_PIXELFORMAT_ARGB8888);
                        bool ok=surface&&!SDL_RenderReadPixels(SDL_GetRenderer(window),nullptr,SDL_PIXELFORMAT_ARGB8888,surface->pixels,surface->pitch)&&!SDL_SaveBMP(surface,"discovered-name.bmp");
                        SDL_FreeSurface(surface);if(!ok)return 234;
                    }
                    lv_obj_send_event(lv_obj_get_child(tableBox,0),LV_EVENT_CLICKED,nullptr);
                    if(!detail||lv_label_get_text(nameLabel)!=wanted)return 234;
                }
                lv_textarea_set_text(passwordInput,"invalid");
                click(submitBtn);phase++;continue;
            }
            if(pending.valid()) continue;
            if(scope.lab && phase==3){
                if(lv_label_get_text(note)!=tr("The BMC rejected the username or password.")) return 12;
                SDL_Event event{};
                event.type=SDL_TEXTINPUT;event.text.windowID=SDL_GetWindowID(window);
                SDL_strlcpy(event.text.text,labCode().c_str(),sizeof event.text.text);
                onEvent(nullptr,&event);
                phase=30;continue;
            }
            if(scope.lab && phase==30){
                static int tries=0;
                if(string(lv_textarea_get_text(passwordInput))!=labCode()){
                    if(++tries>100) return 14;
                    continue;
                }
                phase=3;
                click(submitBtn);phase++;continue;
            }
            if(scope.lab && phase==4){
                if(!devices.count(selected.uuid) || devices.at(selected.uuid).model!="Lab Controller"){
                    cerr<<lv_label_get_text(note)<<endl;return 13;
                }
                // 第一次執行時沿用納管前的名稱再改名，第二次確認重新登入後仍保留。
                auto& named=devices.at(selected.uuid);
                const string wanted=u8"機房 A";
                if(named.alias!=wanted&&(named.alias!=u8"待上架 01"||lv_obj_is_hidden(renameBtn)||!rename(" "+wanted+" ")))return 17;
                if(renameDialog::shade||named.alias!=wanted||named.node.name==wanted||
                   selected.name!=wanted||lv_label_get_text(nameLabel)!=wanted||dash11::snapshot11().front().node.name!=wanted)return 17;
                lastPower[selected.uuid].clear(); // 之後必須由取樣重新填入
                openSensors();
                cout<<"managed="<<devices.size()<<endl;
                phase++;
            }
            if(phase==5){
                auto& st=streams[selected.uuid];
                if(!st.error.empty()){cerr<<st.error<<endl;return 20;}
                if(st.count<16) {SDL_Delay(5);continue;}
                if(st.latest.size()!=7)return 21;
                if(st.latest.power!="On"||lastPower[selected.uuid]!="On"||powerShown!=tr("On"))return 21;
                if(st.latest.led!="Lit"||devices.at(selected.uuid).led!="Lit"||summaryShown!=summaryState(selected.uuid))return 21;
                {
                    // 登入仍有效時略過兩輪，第三輪停止。每次都要留下紀錄，完成後還原。
                    auto kept=devices.at(selected.uuid);
                    st.count=0;
                    devices.at(selected.uuid).sample=[]()->Samples{throw SampleError("Denied","HTTP 401 at /test",true);};
                    for(int i=0;i<600&&st.error.empty();i++){pollStreams();SDL_Delay(5);}
                    auto logs=powerLogs(0);
                    if(st.error!="Denied"||devices.at(selected.uuid).sample||logs.size()<3)return 32;
                    for(int i=0;i<3;i++)
                        if(logs[i][4]!="Sensor sampling"||logs[i][5].rfind(string(i?"Skipped":"Stopped")+": HTTP 401 at /test; after 0 rounds, ",0)!=0)return 33;
                    devices.at(selected.uuid)=kept;
                    st.error.clear();st.reason.clear();st.skipped=0;st.count=16;
                }
                auto h=rangeFor(st.latest[0]);
                if(h.size()<16||h.back().state!="OK")return 22;
                Stats testStats;
                for(auto& point:h)testStats.add(point.value);
                if(testStats.lo!=53 || testStats.hi!=94 || testStats.mean()!=70) return 24;
                if(!st.latest[5].low || st.latest[5].warn!=850) return 25;
                auto fan=st.latest[5];fan.value=500;
                if(fan.state()!="Critical")return 26;
                fan.value=NAN;if(fan.state()!="Unknown")return 27;
                adjust(1);if(st.latest[0].warn!=81)return 28;
                adjust(-1);adjust(0);
                {
                    // 上下限分開調整。電壓每次 0.01，按住時連續調整，碰到相鄰門檻時停止。
                    auto kept=st.latest[0];
                    auto& r=st.latest[0];
                    r.id="/test/rail";r.unit="V";r.value=12;r.warn=13.1;r.critical=13.18;r.lowWarn=10.87;r.lowCritical=10.8;
                    renderSensors();
                    auto press=[&](int i,int side,lv_event_code_t code){
                        auto p=lv_obj_get_parent(limitTexts[i]);
                        lv_obj_send_event(lv_obj_get_child(p,lv_obj_get_index(limitTexts[i])+side),code,nullptr);
                    };
                    press(0,2,LV_EVENT_SHORT_CLICKED);press(3,1,LV_EVENT_SHORT_CLICKED);
                    if(r.warn!=13.11||r.critical!=13.18||r.lowWarn!=10.87||r.lowCritical!=10.79)return 402;
                    for(int i=0;i<20;i++)press(2,1,LV_EVENT_LONG_PRESSED_REPEAT);
                    if(r.lowWarn!=10.8||feedback!="Limits would overlap"||string(lv_label_get_text(limitTexts[2])).find("10.8")==string::npos)return 402;
                    press(2,2,LV_EVENT_SHORT_CLICKED);press(1,2,LV_EVENT_CLICKED);
                    if(r.lowWarn!=10.81||r.critical!=13.18)return 402;
                    adjust(0);
                    // 只有下限時調整的就是下限，並且只顯示一列。
                    r.low=true;r.warn=11.5;r.critical=11.1;r.lowWarn=r.lowCritical=NAN;renderSensors();
                    adjust(2);if(r.critical!=11.11||limitTexts[2])return 402;
                    adjust(0);st.latest[0]=kept;feedback.clear();renderSensors();
                }
                frozenEnd=h.front().ms;
                if(!rangeFor(st.latest[0]).empty())return 29;
                frozenEnd=0;
                feedback.clear();comparing=true;renderSensors();exportSensor();
                if(feedback.find("Saved:")!=0)return 23;
                cout<<"sensor samples="<<st.count<<endl;
                // 由對話框設定指示燈，再恢復原狀供下一次執行使用。
                for(string wanted:{"Blinking","Lit"}){
                    lv_obj_send_event(ledBtn,LV_EVENT_CLICKED,nullptr);
                    if(!ledDialog::shade)return 30;
                    lv_obj_send_event(ledDialog::choices.at(wanted),LV_EVENT_CLICKED,nullptr);
                    pollLed();
                    if(ledDialog::shade||!ledWork.valid())return 30;
                    ledWork.wait();pollLed();
                    if(devices.at(selected.uuid).led!=wanted||lv_label_get_text(note)!=tr("Indicator LED updated.")){
                        cerr<<lv_label_get_text(note)<<endl;return 31;
                    }
                }
                phase++;
            }
            lv_refr_now(disp);
            if(SDL_getenv("BMC_CAPTURE")){
                auto r=SDL_GetRenderer(window);
                auto surface=SDL_CreateRGBSurfaceWithFormat(0,1280,800,32,SDL_PIXELFORMAT_ARGB8888);
                if(!r || !surface || SDL_RenderReadPixels(r,nullptr,SDL_PIXELFORMAT_ARGB8888,
                    surface->pixels,surface->pitch) || SDL_SaveBMP(surface,"dashboard.bmp")) return 7;
                SDL_FreeSurface(surface);
            }
            cout<<"GUI nodes="<<report.nodes.size()<<endl;
            if(scope.lab){
                // 從詳情開啟時返回詳情，從監控清單開啟時返回清單。
                auto back=[]{renderSensors();lv_obj_send_event(lv_obj_get_child(monitor,0),LV_EVENT_CLICKED,nullptr);};
                back();
                if(monitor||!detail)return 180;
                closeDetail();
                dash11::go(dash11::Monitoring);
                lv_obj_send_event(lv_obj_get_child(tableBox,0),LV_EVENT_CLICKED,nullptr);
                if(!monitor||!detail)return 181;
                renderSensors();lv_obj_update_layout(monitor);
                auto title=lv_obj_get_child(lv_obj_get_child(monitor,0),0);
                if(string(lv_label_get_text(title)).find(tr("Back"))==string::npos||lv_obj_get_width(title)>134)return 182;
                back();
                if(monitor||detail||dash11::view!=dash11::Monitoring)return 181;
                {
                    // 裝置詳情與感測器頁的固定文字在各語言都要翻譯。
                    vector<unique_ptr<lang10::Fonts>> kept;
                    string bad;
                    auto id=selected.uuid;
                    auto node=devices.at(id).node;
                    auto shot=[&](const string& name){
                        if(!SDL_getenv("BMC_CAPTURE"))return;
                        lv_refr_now(disp);
                        auto surface=SDL_CreateRGBSurfaceWithFormat(0,1280,800,32,SDL_PIXELFORMAT_ARGB8888);
                        if(surface&&!SDL_RenderReadPixels(SDL_GetRenderer(window),nullptr,SDL_PIXELFORMAT_ARGB8888,surface->pixels,surface->pitch))SDL_SaveBMP(surface,name.c_str());
                        SDL_FreeSurface(surface);
                    };
                    auto check=[&](lv_obj_t* o,const string& where){lv_obj_update_layout(o);rawText(o,where,bad);wideText(o,where,bad);if(auto poor=lowContrast(o);!poor.empty())bad+=where+" low contrast\n"+poor;};
                    for(auto& code:lang10::codes){
                        kept.push_back(move(lang10::fonts));
                        if(!lang10::load(code))return 329;
                        openDetail(node);showLogin();if(crowded(detail))return 428;check(detail,code+" detail");shot("lang-"+code+"-detail.bmp");
                        {
                            // 已登入時顯示登入資訊，不顯示登入表單。
                            auto& now=devices.at(node.uuid);auto kept=now.power;
                            now.power=[](const string&)->PowerResult{return {};};formOpen=false;
                            showSummary();check(detail,code+" signed in");shot("lang-"+code+"-signed.bmp");
                            if(!formCovered())return 363;
                            now.power=kept;showSummary();
                            if(formCovered()!=bool(kept))return 363;
                        }
                        for(string text:{"The BMC rejected the username or password.","Signed in. Choose a function above to manage this device.","Enter a password to save."}){
                            notice(text);check(note,code+" note");
                            if(lv_obj_get_x(note)+lv_obj_get_width(note)>1250)bad+=code+" note too long: "+text+"\n";
                        }
                        lv_textarea_set_text(passwordInput,"x");reviewPassword(false);
                        if(!credentialDialog)return 329;
                        check(credentialDialog,code+" password");shot("lang-"+code+"-password.bmp");
                        lv_obj_delete(credentialDialog);credentialDialog=nullptr;
                        openSensors();
                        auto& st=streams[id];
                        for(int step=0;step<5;step++){
                            comparing=step==1;frozenEnd=step==1?nowMs():0;
                            feedback=step==1?"Saved: sensors-1.csv":step==2?"Local threshold saved. Applies to the next reading.":"";
                            if(step==3){st.error="Endpoint unreachable or timed out";st.reason="timeout at /redfish/v1/Chassis";}
                            if(step==4){st.error.clear();st.reason.clear();}
                            auto values=st.latest;
                            if(step==1&&!st.latest[focusIndex].low){auto& s=st.latest[focusIndex];s.lowWarn=10.87;s.lowCritical=-10.85;}
                            if(step==4)st.latest.clear();
                            renderSensors();check(monitor,code+" sensors "+to_string(step));
                            if(step<2)shot("lang-"+code+"-sensors-"+to_string(step)+".bmp");
                            if(step==1&&code=="zh-TW"){
                                auto paint=[](int theme){
                                    prefs::saved[prefs::Theme]=theme;
                                    lv_obj_set_style_bg_color(monitor,lv_color_hex(prefs::color(0x0a1525)),0);renderSensors();
                                };
                                paint(1);check(monitor,code+" light sensors");shot("light-sensors.bmp");paint(0);
                            }
                            st.latest=values;
                        }
                        comparing=false;frozenEnd=0;feedback.clear();
                        lv_obj_delete(monitor);monitor=nullptr;closeDetail();
                        {
                            auto& d=devices.at(id);auto call=d.power;d.power={};
                            for(auto [view,name]:{pair<dash11::View,string>{dash11::Home,"home"},{dash11::InventoryView,"devices"},{dash11::Monitoring,"monitoring"}}){
                                dash11::go(view);lv_timer_handler();arrange11();
                                check(tableBox,code+" "+name+" sign in");shot("lang-"+code+"-"+name+".bmp");
                            }
                            d.power=call;
                        }
                    }
                    kept.push_back(move(lang10::fonts));
                    if(!lang10::load("en-US"))return 329;
                    // 先以目前的字型重畫並完成延後的刪除，再換回原本的字型。
                    dash11::go(dash11::Monitoring);lv_timer_handler();
                    lang10::fonts.swap(kept.front());
                    dash11::go(dash11::Monitoring);lv_timer_handler();
                    if(!bad.empty()){cerr<<bad;return 329;}
                }
                {
                    // 未確認過時不顯示按鈕。取消視窗不變更紀錄，確認後結束登入並重新檢查該端點。
                    auto shot=[&](const char* name){
                        lv_refr_now(disp);
                        auto surface=SDL_CreateRGBSurfaceWithFormat(0,1280,800,32,SDL_PIXELFORMAT_ARGB8888);
                        bool ok=surface&&!SDL_RenderReadPixels(SDL_GetRenderer(window),nullptr,SDL_PIXELFORMAT_ARGB8888,surface->pixels,surface->pitch)&&!SDL_SaveBMP(surface,name);
                        SDL_FreeSurface(surface);return ok;
                    };
                    auto id=selected.uuid;
                    auto node=devices.at(id).node;
                    const string given=devices.at(id).alias;
                    openDetail(node);
                    if(!lv_obj_is_hidden(trustBtn))return 219;
                    // 檢視憑證不變更確認紀錄，離開後不再顯示。
                    auto view=[&]{
                        lv_obj_send_event(certBtn,LV_EVENT_CLICKED,nullptr);
                        if(!certWork.valid()||lv_label_get_text(note)!=tr("Reading the certificate..."))return false;
                        certWork.wait();pollCert();
                        return trustDialog::shade&&!trustDialog::confirmButton&&!trustDialog::removing;
                    };
                    auto closeView=[]{lv_obj_send_event(trustDialog::cancelButton,LV_EVENT_CLICKED,nullptr);pollTrust();return !trustDialog::shade;};
                    if(!view()||trustDialog::issue.cert.fingerprint.size()!=95||!trustDialog::issue.previous.empty()||
                       (SDL_getenv("BMC_CAPTURE")&&!shot("trust-view.bmp"))||!closeView()||!trust::find(node.endpoint).pin.empty())return 412;
                    lv_obj_send_event(certBtn,LV_EVENT_CLICKED,nullptr);
                    closeDetail();certWork.wait();pollCert();
                    if(trustDialog::shade||certWork.valid())return 412;
                    trust::remember(node.endpoint,trust::inspect(node.endpoint));
                    openDetail(node);lv_obj_update_layout(detail);
                    if(lv_obj_is_hidden(trustBtn))return 220;
                    showLogin();if(crowded(detail))return 428;
                    formOpen=false;showSummary();
                    if(SDL_getenv("BMC_CAPTURE")&&!shot("trust-button.bmp"))return 220;
                    if(!view()||trustDialog::issue.previous!=trustDialog::issue.cert.fingerprint||!closeView())return 413;
                    bool heard=any_of(report.nodes.begin(),report.nodes.end(),[&](auto& x){return x.uuid==id&&x.announced;});
                    if(!heard)return 242;
                    lv_obj_send_event(trustBtn,LV_EVENT_CLICKED,nullptr);
                    if(!trustDialog::shade||!trustDialog::removing)return 221;
                    if(SDL_getenv("BMC_CAPTURE")&&!shot("trust-remove.bmp"))return 221;
                    lv_obj_send_event(trustDialog::cancelButton,LV_EVENT_CLICKED,nullptr);pollTrust();
                    if(trustDialog::shade||trust::find(node.endpoint).pin.empty()||!devices.at(id).sample||
                       given.empty()||devices.at(id).alias!=given||loadNames().at(id)!=given)return 222;
                    lv_obj_send_event(trustBtn,LV_EVENT_CLICKED,nullptr);
                    lv_obj_send_event(trustDialog::confirmButton,LV_EVENT_CLICKED,nullptr);pollTrust();
                    if(!trust::find(node.endpoint).pin.empty()||devices.at(id).sample||
                       report.nodes.size()!=9||!recheckWork.valid()||powerLogs(0)[0][4]!="Remove certificate trust")return 223;
                    if(detail||dash11::view!=dash11::Monitoring||status!="Certificate trust removed.")return 241;
                    openDetail(node);
                    if(!lv_obj_is_hidden(trustBtn))return 223;
                    // 自訂名稱一併刪除，畫面與清單恢復回報的名稱。
                    if(!devices.at(id).alias.empty()||!loadNames().empty()||!customNames.empty()||
                       lv_label_get_text(nameLabel)!=node.name||name11(node)!=node.name)return 237;
                    if(!lv_obj_is_hidden(renameBtn))return 239; // 尚未重新驗證，不可命名
                    recheckWork.wait();pollTrust();
                    if(report.nodes.back().announced!=heard)return 242; // 保留 SSDP 結果
                    if(checkingTrust()||report.nodes.size()!=10||report.nodes.back().uuid!=id||!report.issues.empty()||lv_obj_is_hidden(renameBtn))return 224;
                    // 憑證未通過時改提示先確認憑證，不送出密碼。
                    auto kept=report;
                    report.nodes.pop_back();report.issues.push_back({node.endpoint,{},""});submit();
                    if(pending.valid()||lv_label_get_text(note)!=tr("Confirm the certificate in Discovery before signing in."))return 225;
                    showSummary();lv_obj_send_event(renameBtn,LV_EVENT_CLICKED,nullptr);
                    if(!lv_obj_is_hidden(renameBtn)||renameDialog::shade)return 239;
                    renameDialog::open(node.name,u8"不可儲存");renameDialog::choice=renameDialog::Save;pollRename();
                    if(renameDialog::shade||!loadNames().empty()||name11(node)!=node.name)return 240;
                    // 憑證已變更的裝置取消後改為待確認，不需要重新檢查。
                    auto cert=trust::inspect(node.endpoint);
                    trust::remember(node.endpoint,cert);
                    report.issues.back().previous=cert.fingerprint;
                    removeTrust(node.endpoint);
                    if(!report.issues.back().previous.empty()||recheckWork.valid()||!trust::find(node.endpoint).pin.empty())return 226;
                    // 尚未納管的裝置同樣刪除名稱。
                    auto saved=devices.at(id);devices.erase(id);
                    renameDevice(id,given);customNames[id]=given;
                    report=kept;trust::remember(node.endpoint,cert);
                    openDetail(node);
                    if(lv_label_get_text(nameLabel)!=given)return 238;
                    removeTrust(node.endpoint);
                    if(detail||!loadNames().empty()||!customNames.empty()||name11(node)!=node.name)return 238;
                    recheckWork.wait();pollTrust();
                    devices[id]=saved;devices.at(id).alias=customNames[id]=given;renameDevice(id,given);
                    report=kept;dash11::go(dash11::Monitoring);
                }
                click(listBtn);
                if(!managedOnly || rows.size()!=1) return 15;
                if(SDL_getenv("BMC_TEST_REMOVE")){
                    // 移除裝置一併取消憑證確認。第一次按只提示，探索進行中不移除。
                    auto id=selected.uuid;
                    auto node=devices.at(id).node;
                    trust::remember(node.endpoint,trust::inspect(node.endpoint));
                    openDetail(node);lv_obj_update_layout(detail);
                    lv_obj_send_event(removeBtn,LV_EVENT_CLICKED,nullptr);
                    if(!detail||lv_label_get_text(note)!=tr(removalHint(true,true))||trust::find(node.endpoint).pin.empty()||!devices.count(id))return 227;
                    lv_obj_update_layout(detail);
                    if(lv_obj_get_x(note)+lv_obj_get_width(note)>1220)return 227;
                    if(SDL_getenv("BMC_CAPTURE")){
                        lv_refr_now(disp);
                        auto surface=SDL_CreateRGBSurfaceWithFormat(0,1280,800,32,SDL_PIXELFORMAT_ARGB8888);
                        bool ok=surface&&!SDL_RenderReadPixels(SDL_GetRenderer(window),nullptr,SDL_PIXELFORMAT_ARGB8888,surface->pixels,surface->pitch)&&!SDL_SaveBMP(surface,"remove-device.bmp");
                        SDL_FreeSurface(surface);if(!ok)return 227;
                    }
                    active=true;lv_obj_send_event(removeBtn,LV_EVENT_CLICKED,nullptr);active=false;
                    if(!detail||!devices.count(id)||trust::find(node.endpoint).pin.empty()||loadDevices().size()!=1)return 228;
                    lv_obj_send_event(removeBtn,LV_EVENT_CLICKED,nullptr);
                    if(detail||devices.count(id)||!trust::find(node.endpoint).pin.empty()||!recheckWork.valid()||
                       powerLogs(0)[0][4]!="Remove certificate trust")return 229;
                    recheckWork.wait();pollTrust();
                    if(none_of(report.nodes.begin(),report.nodes.end(),[&](auto& x){return x.uuid==id;}))return 230;
                    if(!loadDevices().empty()) return 16;
                    // 移除後恢復回報的名稱，仍可重新命名，留白則清除。
                    auto found=*find_if(report.nodes.begin(),report.nodes.end(),[&](auto& x){return x.uuid==id;});
                    if(name11(found)!=found.name||!loadNames().empty())return 235;
                    openDetail(found);
                    if(!rename(u8"備用")||name11(found)!=u8"備用"||!rename("")||name11(found)!=found.name||
                       lv_label_get_text(nameLabel)!=found.name||!loadNames().empty()||!customNames.empty())return 236;
                    closeDetail();
                }
            }
            break;
        }
        if(prefs::saved[prefs::AutoScan] && !remotePanel.work.valid() && !work06.valid() && !checkingTrust() && !active && finished && SDL_TICKS_PASSED(SDL_GetTicks(),next)) begin();
        SDL_Delay(8);
    }
    canExit113=false;
    if(!smoke)saveWindow113(window);
    cancelFlag=true;
    if(job.valid()) job.wait();
    if(trustWork.valid()) trustWork.wait();
    if(recheckWork.valid()) recheckWork.wait();
    if(pending.valid()) pending.wait();
    for(auto& j:signing17.jobs)j.second.wait();
    signing17={};
    if(update07.task.valid()){update07.task.wait();tick07();}
    if(remotePanel.work.valid()){remotePanel.work.wait();poll08(true);}
    dropRead06();for(auto& f:dropped06)f.wait();
    if(work06.valid()){work06.wait();poll06();}
    stop07=true;if(support07.task.valid())support07.task.wait();
    stop15=true;if(hardware15.task.valid())hardware15.task.wait();
    stop08=true;if(support08.task.valid())support08.task.wait();
    if(support08.write.valid()){support08.write.wait();pollBoot08();}
    stopInstall07();
    if(ledWork.valid()){ledWork.wait();pollLed();}
    stopQueue();follows.clear();feeds.clear();if(sending.valid())sending.wait();closeNotifications();
    for(auto& entry:devices)haltSampling(entry.second);
    options04.clear();streams.clear();devices.clear();
    closeInventory();
    SDL_SetEventFilter(nullptr,nullptr);
    lv_obj_clean(lv_screen_active());lang10::fonts.reset();
    lv_deinit();
    SDL_Quit();
    return 0;
}
}

int main(int argc,char** argv){

    bool cli=false,smoke=false,stop=false;
    if(!startNetwork()) return 2;
    try {
        scope=parseScope(rangeName);
        for(int i=1;i<argc;i++){
            string arg=argv[i];
            if(arg=="--local"&&i+1<argc){
                local09=argv[++i];
                if(!regex_match(local09,regex("[a-zA-Z0-9_.-]{1,40}")))return 2;
            }
            else if(arg=="--restore"&&i+1<argc)restoreName09=argv[++i];
            else if(arg=="--scan") cli=true;
            else if(arg=="--power-test"){powerTestMode=true;smoke=true;}
            else if(arg=="--smoke") smoke=true;
            else if(arg=="--cancel-test") stop=cli=true;
            else if(arg=="--scope" && i+1<argc) {scope=parseScope(rangeName=argv[++i]);rangeFixed=true;}
            else if(arg=="--lab"){scope=Scope{};rangeName="Loopback lab";}
            else throw invalid_argument("Usage: manager [--lab | --scope IPv4/prefix] [--scan]");
        }
        launchScope=scope;
        if(smoke && (!scope.lab || labCode().size()!=12 || !SDL_getenv("BMC_SIM_AUDIT"))) return 2;
        int rc=0;
        if(cli){
            if(!local09.empty()||!restoreName09.empty())return 2;
            access09::initialize(data09(false));
            access09::user=access09::lookup(access09::policy,access09::osIdentity());
            access09::require('d');
            if(!access09::user.global())return 2;
            if(!scope.lab&&!rangeFixed){
                prefs::file=prefs::location(data09(false),access09::user.principal);
                loadRange();useRange(prefs::savedRange);
            }
            trust::open(data09(false));
            auto f=async(launch::async,discover,scope,ref(cancelFlag));
            if(stop){SDL_Delay(70);cancelFlag=true;}
            auto r=f.get();
            cout<<"nodes="<<r.nodes.size()<<" ssdp="<<ssdp(r)<<" failed="<<r.failed
                <<" conflicts="<<r.conflicts<<" cancelled="<<cancelFlag<<' '<<r.error<<endl;
            for(auto& n:r.nodes) cout<<n.uuid<<" "<<n.endpoint<<endl;
            for(auto& c:r.issues) cout<<"certificate "<<c.endpoint<<(c.previous.empty()?" unconfirmed ":" changed ")<<c.cert.fingerprint<<endl;
        } else rc=runGui(smoke);
        endNetwork();
        return rc;
    }catch(const exception& e){cerr<<e.what()<<endl;endNetwork();return 2;}
}
