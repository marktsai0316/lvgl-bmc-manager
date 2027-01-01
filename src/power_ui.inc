extern string eventStatus,eventTerm,imeText;
string auditTerm,auditDevice,auditGroup; // 稽核頁的篩選條件
int auditKind=0,auditAge=0;
vector<string> clearing04; // 等待確認清除的稽核紀錄編號
// 各頁清單的篩選條件，分別保留。排程頁的 state 是動作、power 是狀態。
struct ListFilter05 {
    string term,device,group;
    int state=0,power=0;
};
map<int,ListFilter05> listFilters05={{0,{}},{1,{}},{2,{}},{5,{}},{6,{}},{7,{}},{9,{}}};
bool freeText04(const string* v){ // 搜尋欄可輸入中文等文字
    return v==&eventTerm||v==&auditTerm||any_of(listFilters05.begin(),listFilters05.end(),[v](auto& f){return v==&f.second.term;});
}
extern vector<string> openedEvent;
bool clearOpen05();
void closeClear05();
extern string proposed06;
string* pasteField07();
lv_obj_t *powerPanel=nullptr;
bool powerTestMode=false,reviewing=false;
Schedule draft;
int section=0,offset04=0,mode04=0;
string groupPath,tags04,newName,when04,gap04="5",confirm04;
string* editing=nullptr;
deque<function<void()>> handlers;
const string modes[]={"Now","Once","Daily","Weekly"};
// 各分頁都從側欄開啟，並保留側欄。
lv_obj_t* host04=nullptr; // 目前放置元件的容器
lv_obj_t* rail11();
int railWidth11();
void arrange11();
bool covered11();
bool raised04=false; // 暫時蓋在裝置詳情或其他視窗上，按 Back 返回
bool paged04(){return powerPanel&&!raised04;}
string single04; // 單機管理中的裝置，空白表示側欄頁面
void restoreSolo04();
void dropRead06();
bool planBack04=false; // 電源控制頁從排程頁開啟，返回時回到排程頁
void navigate04(int n){
    if(n!=5)dropRead06();
    if(n||section)planBack04=false;
    section=n;offset04=0;editing=nullptr;openedEvent.clear();closeClear05();reviewing=false;powerDirty=true;
    // 移到側欄下層，側欄才能顯示並接受點選。
    if(paged04()&&lv_obj_get_index(powerPanel)>lv_obj_get_index(rail11()))lv_obj_move_to_index(powerPanel,lv_obj_get_index(rail11()));
}
// 從側欄離開時使用，不可在面板自己的事件中呼叫。
void closePower04(){
    if(!powerPanel)return;
    lv_obj_delete(powerPanel);powerPanel=host04=nullptr;raised04=false;dropRead06();restoreSolo04();
    editing=nullptr;openedEvent.clear();closeClear05();listBar::events=groupBar::events=groupBar::held=false;
}
void openPower(){
    raised04=planBack04=false;
    powerPanel=host04=box(lv_screen_active(),0,0,lv_pct(100),lv_pct(100),0x091626,0);
    navigate04(0);
}
bool menuOpen05();
void closeMenus05();
void escape04();
void powerKey(SDL_Event& e){
    if(menuOpen05()&&e.type==SDL_KEYDOWN&&e.key.keysym.sym==SDLK_ESCAPE){closeMenus05();return;}
    if(clearOpen05()){
        if(e.type==SDL_KEYDOWN&&e.key.keysym.sym==SDLK_ESCAPE){closeClear05();powerDirty=true;}
        return;
    }
    if(!openedEvent.empty()){
        if(e.type==SDL_KEYDOWN&&e.key.keysym.sym==SDLK_ESCAPE){openedEvent.clear();powerDirty=true;}
        return;
    }
    if(e.type==SDL_KEYDOWN&&e.key.keysym.sym==SDLK_ESCAPE){
        if(!e.key.repeat&&imeText.empty())escape04();
        return;
    }
    if(!editing)return;
    if(section==3||section==4||freeText04(editing))offset04=0;
    if(e.type==SDL_KEYDOWN&&e.key.keysym.sym==SDLK_v&&(e.key.keysym.mod&KMOD_CTRL)&&editing==pasteField07()){
        if(auto text=SDL_GetClipboardText()){
            auto hash=fw::cleanHash(text);SDL_free(text);
            if(hash.empty())powerMessage="The SHA-256 must be 64 hexadecimal characters.";
            else{*editing=hash;powerMessage.clear();}
        }
        powerDirty=true;return;
    }
    if(e.type==SDL_KEYDOWN){
        if(e.key.keysym.sym==SDLK_BACKSPACE&&!editing->empty())lang10::eraseLast(*editing);
        if(e.key.keysym.sym==SDLK_RETURN)editing=nullptr;
        if(editing&&e.key.keysym.sym==SDLK_a&&(e.key.keysym.mod&KMOD_CTRL))editing->clear();
    }
    if(e.type==SDL_TEXTINPUT&&freeText04(editing)){
        if(editing->size()+strlen(e.text.text)<=120)*editing+=e.text.text;
    }else if(e.type==SDL_TEXTINPUT)for(unsigned char c:string(e.text.text))
        if(c>=32&&c<127&&editing->size()<(editing==&proposed06||editing==pasteField07()?120:40))*editing+=char(c);
    powerDirty=true;
}
string failure04; // 最近一次操作失敗的訊息，以不同顏色顯示
void onClick04(lv_obj_t* o,function<void()> fn){
    handlers.push_back(move(fn));
    lv_obj_add_event_cb(o,[](lv_event_t* e){
        editing=nullptr;powerDirty=true;failure04.clear();closeMenus05();
        try{(*static_cast<function<void()>*>(lv_event_get_user_data(e)))();}
        catch(const exception& ex){(section==4?eventStatus:powerMessage)=failure04=ex.what();}
    },LV_EVENT_CLICKED,&handlers.back());
}
lv_obj_t* act(int x,int y,int w,string text,function<void()> fn,bool highlight=false,bool translate=true){
    auto t=button(host04,x,y,w,text,[](lv_event_t*){},highlight,translate);
    onClick04(lv_obj_get_parent(t),move(fn));
    return t;
}
void edit04(int x,int y,int w,string& v,string hint){
    auto shown=v+(editing==&v?imeText:"");
    string s=shown.empty()?tr(hint):lang10::tail(shown,max(1,w/(freeText04(&v)?16:10)-3));
    auto t=act(x,y,w,s+(editing==&v?" |":""),[&v]{editing=&v;},editing==&v,false);
    if(shown.empty())lv_obj_set_style_text_opa(t,LV_OPA_50,0); // 提示文字較淡，避免誤認為已填入
}
void line04(int x,int y,int width,string s,int color=ink,int height=0){
    auto l=label(host04,x,y,s,color);
    lv_obj_set_width(l,width);lv_label_set_long_mode(l,LV_LABEL_LONG_MODE_DOTS);
    if(height)lv_obj_set_height(l,height);
}
enum class Offer04 {No,Yes,Reading,Unknown};
Offer04 offer04(const Target&,const string&);
void review04(){
    if(draft.targets.empty()||draft.action.empty())throw runtime_error("Choose devices and an action first.");
    if(any_of(draft.targets.begin(),draft.targets.end(),[](auto& t){return offer04(t,draft.action)==Offer04::No;}))
        throw runtime_error("Not every selected device supports this action.");
    if(gap04.empty()||gap04.size()>4||gap04.find_first_not_of("0123456789")!=string::npos||stoi(gap04)>3600)
        throw runtime_error("Gap must be 0 to 3600 seconds.");
    draft.gap=stoi(gap04);
    draft.due=mode04?parseLocal(when04):0;
    if(mode04&&draft.due<=time(nullptr))throw runtime_error("Choose a future local time.");
    draft.repeat=max(0,mode04-1);
    confirm04.clear();reviewing=true;offset04=0;editing=&confirm04;
    powerMessage="Check every target. Unsupported devices will be skipped.";
}
void approve04(){
    access09::require('p');
    for(auto& t:draft.targets)if(!permitted09('p',t.uuid))throw runtime_error("Outside authorized group");
    if(mode04&&!access09::user.global())throw runtime_error("Schedules require global power access");
    if(!reviewing||confirm04!="YES")throw runtime_error("Type YES to confirm.");
    if(draft.due&&draft.due<=time(nullptr))throw runtime_error("Time elapsed. Edit the start time.");
    if(!draft.id)draft.id=jobId();
    else if(plans.count(draft.id)&&plans.at(draft.id).enabled)throw runtime_error("Pause the schedule before editing.");
    draft.enabled=true;
    if(draft.due){
        savePlan(draft);plans[draft.id]=draft;stamp(draft,"Scheduled");
        powerMessage="Scheduled while this application stays open.";
    }else enqueue(draft);
    if(!single04.empty()){
        // 單機管理留在原頁，結果顯示在最近的操作。
        auto targets=draft.targets;
        navigate04(0);draft={};draft.targets=targets;mode04=0;
        return;
    }
    navigate04(draft.due?2:access09::user.can('a')?3:0); // 沒有稽核權限時留在電源頁
    draft={};mode04=0;
}
void editJob(Schedule j){
    draft=j;mode04=j.repeat+1;gap04=to_string(j.gap);when04=dateText(j.due);
    navigate04(0);planBack04=single04.empty();
}
// 從排程頁新增，時間模式先選擇單次。
void newPlan04(){
    draft={};mode04=1;gap04="5";when04=dateText(time(nullptr)+300);
    navigate04(0);planBack04=true;
    powerMessage="Choose devices, an action and a time for the schedule.";
}
// 目前的裝置名稱。裝置移除後只剩端點可供辨識。
string deviceName04(const string& uuid){
    auto it=devices.find(uuid);
    return it==devices.end()?"-":displayName(it->second);
}
// 上行為裝置名稱，下行為端點與登入帳號。
void deviceCell04(lv_obj_t* row,int x,int y,int width,const string& uuid,const string& endpoint,const string& account=""){
    const string lines[]={deviceName04(uuid),endpoint+(account.empty()?"":" / "+account)};
    for(int i=0;i<2;i++){
        auto t=label(row,x,y+18*i,lines[i],i?muted:ink);
        lv_obj_set_size(t,width,20);lv_label_set_long_mode(t,LV_LABEL_LONG_MODE_DOTS);
    }
}
// 稽核保存英文原文，顯示時翻譯認得的部分。裝置與帳號名稱、代碼與數值保留原文。
string action04(const string& raw){
    for(const string start:{"Indicator LED","Boot once","Remote"})
        if(raw.rfind(start+" ",0)==0){
            auto rest=raw.substr(start.size()+1);
            return tr(start)+" "+tr(rest=="Cd"?"CD / DVD":rest=="Hdd"?"Hard disk":rest=="BiosSetup"?"BIOS setup":rest=="Pxe"?"PXE":rest);
        }
    string text;
    for(size_t at=0;;){
        auto next=raw.find(" / ",at);
        auto part=raw.substr(at,next==string::npos?next:next-at);
        // 新增與刪除後面是帳號名稱。
        for(const string start:{"Add ","Delete ","Firmware "})if(part.rfind(start,0)==0&&tr(part)==part){
            text+=tr(start.substr(0,start.size()-1))+" "+part.substr(start.size());part.clear();break;
        }
        text+=tr(part);
        if(next==string::npos)return text;
        text+=" / ";at=next+3;
    }
}
// 結果的最後一段是操作者。
string outcome04(const string& raw){
    // BIOS 讀取紀錄以逗號分段，「原因 數量」只翻譯原因。
    if(raw.rfind("editable ",0)==0||raw.rfind("read only, ",0)==0){
        auto tail=raw.rfind(" / ");
        string text;
        for(size_t at=0;at<tail;){
            auto next=min(raw.find(", ",at),tail);
            auto part=raw.substr(at,next-at),count=string();
            if(part.rfind("read only: ",0)==0){text+=tr("read only: ");part.erase(0,11);}
            auto space=part.rfind(' ');
            if(space!=string::npos&&part.find_first_not_of("0123456789",space+1)==string::npos&&tr(part.substr(0,space))!=part.substr(0,space)){
                count=part.substr(space);part.resize(space);
            }
            text+=(count.empty()?lang10::say(part):tr(part))+count;
            if(next<tail)text+=", ";
            at=next+2;
        }
        return tail==string::npos?raw:text+raw.substr(tail);
    }
    string text;
    for(size_t at=0;;){
        auto next=raw.find(" / ",at);
        if(next==string::npos)return text+raw.substr(at);
        text+=lang10::say(raw.substr(at,next-at))+" / ";at=next+3;
    }
}
// 稽核清單以捲軸瀏覽，offset04 是第一列的索引。捲動時只重畫看得到的列。
const int auditLines=9,auditX[]={8,158,276,500,676,962};
lv_obj_t *auditBox=nullptr,*auditPager=nullptr;
LogRows shownAudit;
int totalAudit=0;
AuditFilter auditFilter;
LogRows foundAudit; // 有搜尋文字時符合的紀錄
const char* const auditKinds[]={"All outcomes","Succeeded","Not confirmed","Failed or stopped","Skipped","Other"};
// 畫面上的動作與結果是翻譯後的文字，原文與譯文都可搜尋。
bool matchAudit(const vector<string>& r){
    auto lower=[](string s){for(char& c:s)if(c>='A'&&c<='Z')c+=32;return s;};
    string all;
    for(auto& part:{deviceName04(r[6]),r[1],r[2],r[3],r[4],action04(r[4]),r[5],outcome04(r[5])})all+=part+"\n";
    return lower(all).find(lower(auditTerm))!=string::npos;
}
// 重畫時沿用上次的搜尋結果，條件或筆數改變才重新比對。
void findAudit(){
    static string prior;
    totalAudit=powerLogCount(auditFilter);
    if(auditTerm.empty()){foundAudit.clear();prior.clear();return;}
    auto newest=powerLogs(0,{},1);
    auto& f=auditFilter;
    string key=auditTerm+"\n"+f.device+"\n"+f.group+"\n"+f.outcome+"\n"+to_string(auditAge)+"\n"+to_string(totalAudit)+"\n"+
        to_string(powerLogCount())+"\n"+(newest.empty()?"":newest[0][0]+newest[0][5])+"\n"+tr("All outcomes");
    if(key!=prior){
        foundAudit=powerLogs(0,f,-1);
        foundAudit.erase(remove_if(foundAudit.begin(),foundAudit.end(),[](auto& r){return !matchAudit(r);}),foundAudit.end());
        prior=key;
    }
    totalAudit=int(foundAudit.size());
}
void drawAudit(){
    try{
        if(auditTerm.empty())shownAudit=powerLogs(offset04,auditFilter,auditLines);
        else{
            int from=min(offset04,int(foundAudit.size())),to=min(from+auditLines,int(foundAudit.size()));
            shownAudit.assign(foundAudit.begin()+from,foundAudit.begin()+to);
        }
    }
    catch(const exception& ex){powerMessage=ex.what();return;}
    lv_obj_clean(auditBox);
    for(int n=0;n<int(shownAudit.size());n++){
        auto& cells=shownAudit[n];
        auto row=box(auditBox,0,50*n,964,48,n%2?panel:0x192e45,6);
        deviceCell04(row,auditX[2],7,218,cells[6],cells[2],cells[3]);
        const string texts[]={dateText(stoll(cells[0])),cells[1],"",action04(cells[4]),outcome04(cells[5])};
        for(int i=0;i<5;i++){
            if(i==2)continue;
            auto t=label(row,auditX[i],7,texts[i],i==4?teal:ink);
            lv_obj_set_size(t,auditX[i+1]-auditX[i]-6,36);lv_label_set_long_mode(t,LV_LABEL_LONG_MODE_DOTS);
        }
        // 結果常比欄位長，點選後在下方顯示全文。
        auto hit=box(row,auditX[4]-8,0,auditX[5]-auditX[4]+8,46,0,0);
        lv_obj_set_style_bg_opa(hit,LV_OPA_TRANSP,0);
        lv_obj_set_clickable(hit,true);
        lv_obj_add_event_cb(hit,[](lv_event_t* e){
            auto i=reinterpret_cast<uintptr_t>(lv_event_get_user_data(e));
            if(i>=shownAudit.size())return;
            auto& text=shownAudit[i][5];
            powerMessage=text.substr(0,text.rfind(" / "));powerDirty=true;
        },LV_EVENT_CLICKED,reinterpret_cast<void*>(uintptr_t(n)));
    }
    lv_label_set_text(auditPager,totalAudit?(to_string(offset04+1)+" - "+to_string(offset04+int(shownAudit.size()))+"   /   "+to_string(totalAudit)).c_str():"");
}
// 既有群組與裝置數，上層群組包含子群組的裝置。
vector<pair<string,int>> folders04;
void listGroups04(){
    map<string,int> found;
    for(auto& [id,d]:devices){
        auto it=groups.find(id);
        if(it==groups.end()||!access09::pathOK(it->second.group))continue;
        for(string folder=it->second.group;;){
            found[folder]++;
            auto cut=folder.rfind('/');
            if(cut==string::npos)break;
            folder.resize(cut);
        }
    }
    folders04.assign(found.begin(),found.end());
}
vector<Target> managed04();
int page11();
// 連線狀態的文字，各頁一致。
string session04(const Target& t){
    auto status=checkTarget(t);
    return tr(status.empty()?"Ready":status);
}
// 開啟該裝置的登入畫面，登入成功或按返回後回到原頁。
void signIn04(const Target& t){
    auto it=devices.find(t.uuid);
    if(it==devices.end()||it->second.node.endpoint!=t.endpoint)throw runtime_error("Skipped: target changed");
    if(detail||pending.valid())return;
    auto node=it->second.node;
    int page=page11();
    lv_obj_delete_async(powerPanel);powerPanel=host04=nullptr;listBar::events=groupBar::events=groupBar::held=false;
    openDetail(node);
    returnPage=max(0,page);
}
// 點選整列時，尚未登入的裝置進入登入畫面，已登入的裝置執行 open。
struct SignInSpot {int x,width;};
const SignInSpot wideSpot{14,964},sharedSpot{14,770},pickSpot{74,532};
void deviceRow04(const Target& t,int y,function<void()> open={},const SignInSpot& s=wideSpot){
    const auto status=checkTarget(t);
    const bool enter=status=="Skipped: sign in required"&&permitted09('m',t.uuid);
    if(!enter&&(!status.empty()||!open))return;
    auto row=box(host04,s.x,y-4,s.width,48,0x192e45,6);
    lv_obj_set_clickable(row,true);
    onClick04(row,enter?[t]{signIn04(t);}:move(open));
}
// 原因較長時分成兩行。
void sessionCell04(int x,int y,int width,const string& status,bool ready){
    lv_point_t size;
    lv_text_get_size(&size,status.c_str(),lang10::font(14),0,0,LV_COORD_MAX,LV_TEXT_FLAG_NONE);
    const bool tall=!ready&&size.x>width;
    line04(x,tall?y+2:y+11,width,status,ready?teal:muted,tall?40:20);
}
// 畫面上有主機電源欄時，連線、電源或燈號和繪製時不同就重畫。
bool listsPower04=false;
string drawnPower04;
string powerKey04(){
    string key;
    for(auto& [id,d]:devices)key+=id+checkTarget({id,d.node.endpoint,d.user})+lastPower[id]+d.led+"\n";
    return key;
}
void powerHead04(int x){label(host04,x,165,"HOST POWER",muted);listsPower04=true;}
// 未登入時無法得知目前的電源狀態，不顯示先前的結果。
void powerCell04(int x,int y,int width,const Target& t,bool ready){
    auto state=ready?lastPower[t.uuid]:"";
    line04(x,y+11,width,ready?tr(state.empty()?"Unknown":state):"-",powerTint(state),20);
}
// 群組與標籤分成兩行，沒有群組時顯示「-」。
void groupCell04(int x,int y,int width,const string& uuid){
    auto it=groups.find(uuid);
    auto a=it==groups.end()?Assignment{}:it->second;
    line04(x,y+2,width,a.group.empty()?"-":a.group,a.group.empty()?muted:ink,20);
    line04(x,y+20,width,a.tags,muted,20);
}
#include "event_ui.inc"
#include "config_ui.inc"
#include "firmware_ui.inc"
#include "firmware_install_ui.inc"
bool installOpen07(){return install07.open;}
string* pasteField07(){return &install07.hash;}
// 選擇一台裝置，供需要單一裝置的頁面使用。always 表示未登入也能選，second 是登入後才有的第二個按鈕。
void chooseDevice04(const char* verb,function<void(const Target&)> pick,bool always=false,const char* second=nullptr,function<void(const Target&)> other={}){
    auto p=host04;
    auto items=managed04();
    if(listFilters05.count(section))filterList05(items);
    else label(p,22,112,"Choose a device",ink,20);
    label(p,22,165,"DEVICE",muted);
    // 有兩個按鈕時各欄縮短並往左移。
    const bool two=second!=nullptr;
    const int group=two?214:266,at=two?346:450,power=two?484:676;
    label(p,group,165,"GROUP / TAGS",muted);
    powerHead04(power);
    label(p,at,165,"SESSION",muted);
    items.erase(remove_if(items.begin(),items.end(),[](auto& t){return !permitted09('v',t.uuid);}),items.end());
    const string action=verb,extra=second?second:"";
    scrollList06(188,51,int(items.size()),[=](int i,int y){
        const Target t=items[i];y+=4;
        auto status=checkTarget(t);
        // 有兩個按鈕時，第一個會離開程式，點選整列執行留在程式內的第二個。
        deviceRow04(t,y,[t,pick,other]{other?other(t):pick(t);},always?sharedSpot:wideSpot);
        deviceCell04(host04,22,y+2,two?184:236,t.uuid,t.endpoint,t.account);
        groupCell04(group,y,two?124:174,t.uuid);
        sessionCell04(at,y,two?130:216,session04(t),status.empty());
        powerCell04(power,y,104,t,status.empty());
        if(two&&status.empty())act(648,y,136,extra,[t,other]{other(t);});
        if(always||status.empty())act(792,y,186,action,[t,pick]{pick(t);},true);
    });
    if(items.empty())emptyList05();
}
#include "remote_ui.inc"
#include "hardware_ui.inc"
#include "led_page.inc"
void refreshOptions04(const string&);
#include "solo_ui.inc"
string auditFilters04(bool shown=false){
    auto word=[&](const char* s){return shown?tr(s):string(s);};
    auto text=word(auditKinds[auditKind])+" / "+word(ages05[auditAge].c_str());
    if(!auditTerm.empty())text+=" / "+auditTerm;
    if(!auditGroup.empty())text+=" / "+auditGroup;
    if(!auditDevice.empty())text+=" / "+deviceName04(auditDevice);
    return text;
}
// 開啟確認視窗時固定要清除的紀錄，之後新增的不會一併清除。
void openClear04(){
    access09::require('a');
    findAudit();
    clearing04.clear();
    for(auto& r:auditTerm.empty()?powerLogs(0,auditFilter,-1):foundAudit)if(r[4]!=clearedAudit)clearing04.push_back(r[7]);
    if(clearing04.empty())powerMessage="No matching records to clear.";
}
// 先備份再刪除。備份失敗時不刪除。
void clearNow04(const vector<string>& ids,const string& filters){
    auto file=save09(false);
    int n=clearPowerLogs(ids,filters+" / Backup created: "+file);
    offset04=0;powerDirty=true;
    powerMessage=to_string(n)+" audit records cleared.   Backup created: "+file;
}
void clearAuditCard(){
    auto card=overlay05(640,300);
    label(card,28,24,"Clear audit records?",ink,20);
    auto scope=label(card,28,70,to_string(clearing04.size())+"   /   "+auditFilters04(true),0xffbe68);
    lv_obj_set_size(scope,584,20);lv_label_set_long_mode(scope,LV_LABEL_LONG_MODE_DOTS);
    auto text=label(card,28,106,"Clears the audit records matching the current filters on this computer. The inventory is backed up first, and the clearing itself is recorded and kept. This cannot be undone here.",muted);
    lv_obj_set_width(text,584);lv_label_set_long_mode(text,LV_LABEL_LONG_MODE_WRAP);
    act(280,236,150,"Cancel",[]{closeClear05();});
    act(442,236,170,"Clear",[]{
        auto ids=clearing04;auto filters=auditFilters04();
        closeClear05();
        sensitive09('a',[ids,filters]{clearNow04(ids,filters);});
    },true);
}
void renderAudit(){
    auto p=host04;
    act(666,34,102,"Clear",openClear04);
    act(780,34,220,"Backup inventory",[]{
        sensitive09('a',[]{powerMessage="Backup created: "+save09(false);});
    });
    const char* names[]={"TIME","JOB","DEVICE","ACTION","OUTCOME"};
    edit04(14,104,200,auditTerm,"Search record / device");
    deviceMenus05(auditGroup,auditDevice);
    vector<string> options;
    for(auto name:auditKinds)options.push_back(tr(name));
    menu05(1,598,150,options,auditKind);
    menu05(2,756,130,{tr("All time"),tr("24 hours"),tr("1 hour")},auditAge);
    act(894,104,92,"Reset",[]{auditTerm.clear();auditDevice.clear();auditGroup.clear();auditKind=auditAge=offset04=0;});
    for(int i=0;i<5;i++)label(p,14+auditX[i],169,names[i],muted);
    auditFilter={auditDevice,auditGroup,auditKind?auditKinds[auditKind]:"",auditAge?(nowMs()-ageMs05[auditAge])/1000:0};
    findAudit();
    if(!totalAudit)label(p,22,236,"No matching records. Reset the filters.",muted);
    auditBox=box(p,14,195,964,454,panel,0);
    auditPager=label(p,698,701,"",muted);
    lv_obj_set_width(auditPager,302);lv_obj_set_style_text_align(auditPager,LV_TEXT_ALIGN_RIGHT,0);
    listBar::top=offset04;
    listBar::create(p,985,195,448,totalAudit,auditLines,[]{offset04=listBar::top;drawAudit();});
    offset04=listBar::top;listBar::events=listBar::track!=nullptr;
    drawAudit();
}
// 依端點排序的已納管裝置。
vector<Target> managed04(){
    vector<Target> items;
    for(auto& [id,d]:devices)items.push_back({id,d.node.endpoint,d.user});
    sort(items.begin(),items.end(),[](auto& a,auto& b){return a.endpoint<b.endpoint;});
    return items;
}
// 選取裝置時讀取 BMC 公告的電源動作。重新讀取期間沿用先前的結果，避免按鈕閃動。
struct Options04 {
    PowerOptions found;
    bool ready=false,stale=true;
    int tries=0;      // 這次選取後已讀取的次數
    long long next=0; // 沒有讀完整時，下一次重讀的時間
    string logged; // 已寫入稽核的內容，相同時不重複
    future<PowerOptions> task;
};
map<string,Options04> options04;
const int optionTries=6;
long long optionStep=3000;
void refreshOptions04(const string& uuid){
    auto it=options04.find(uuid);
    if(it!=options04.end()){it->second.stale=true;it->second.tries=0;it->second.next=0;}
}
void pollOptions04(){
    int busy=0;
    for(auto& [id,o]:options04){
        if(!o.task.valid())continue;
        if(o.task.wait_for(chrono::seconds(0))!=future_status::ready){busy++;continue;}
        PowerOptions got;
        try{got=o.task.get();}catch(const exception&){}
        // 部分 BMC 會短暫拒絕讀取。沒讀到的部分保留先前的結果，隔幾秒再讀，次數有限。
        const bool complete=got.host&&got.bmc;
        auto bmcOnly=[](const string& name){return name=="BMC Reset";};
        PowerOptions next=got;
        if(!got.host&&o.found.host){
            next.host=true;
            for(auto& name:o.found.names)if(!bmcOnly(name))next.names.push_back(name);
        }
        if(!got.bmc&&o.found.bmc){
            next.bmc=true;next.forced=o.found.forced;
            if(any_of(o.found.names.begin(),o.found.names.end(),bmcOnly))next.names.push_back("BMC Reset");
        }
        o.found=next;
        if(!complete&&++o.tries<optionTries&&!o.stale){o.stale=true;o.next=queueMs()+optionStep;}
        o.ready=powerDirty=true;
        auto it=devices.find(id);
        if(it==devices.end()||o.found.note.empty()||o.found.note==o.logged)continue;
        o.logged=o.found.note;
        try{logPower(0,{id,it->second.node.endpoint,it->second.user},"Power / Read",o.logged);}
        catch(const exception& e){powerMessage=e.what();}
    }
    if(!powerPanel||section!=0||reviewing)return;
    for(auto& t:draft.targets){
        if(busy>=4)break;
        if(!checkTarget(t).empty()||!permitted09('p',t.uuid)||!devices.at(t.uuid).powerOptions)continue;
        auto& o=options04[t.uuid];
        if(!o.stale||o.task.valid()||queueMs()<o.next)continue;
        o.stale=false;busy++;powerDirty=true;
        o.task=async(launch::async,devices.at(t.uuid).powerOptions);
    }
}
Offer04 offer04(const Target& t,const string& action){
    auto it=devices.find(t.uuid);
    // 登出後沿用先前讀到的清單。
    bool live=checkTarget(t).empty()&&it->second.powerOptions;
    auto o=options04.find(t.uuid);
    if(o==options04.end()||!o->second.ready)return live?Offer04::Reading:Offer04::Unknown;
    auto& f=o->second.found;
    if(!(action=="BMC Reset"?f.bmc:f.host))return live&&(o->second.stale||o->second.task.valid())?Offer04::Reading:Offer04::Unknown;
    return find(f.names.begin(),f.names.end(),action)==f.names.end()?Offer04::No:Offer04::Yes;
}
// 選取多台時，每一台都支援才能選。讀不到時也不能選，因為送出前需要相同的資料，同樣會被略過。
bool offered04(const string& action){
    return !draft.targets.empty()&&all_of(draft.targets.begin(),draft.targets.end(),[&](auto& t){
        return offer04(t,action)==Offer04::Yes;
    });
}
string offerNote04(){
    if(draft.targets.empty())return "Select devices with + on the left first.";
    bool reading=false,unknown=false,off=false,signedOut=false;
    for(auto& t:draft.targets)signedOut|=checkTarget(t)=="Skipped: sign in required";
    for(auto& a:actions){
        off|=!offered04(a);
        for(auto& t:draft.targets){auto o=offer04(t,a);reading|=o==Offer04::Reading;unknown|=o==Offer04::Unknown;}
    }
    return reading?"Reading the supported actions...":unknown?signedOut?"Sign in to read the supported actions.":!single04.empty()?"Not read. Go back and open this page again.":"Not read. Clear and select again to retry.":!off?"":draft.targets.size()>1?"Only actions shared by all are enabled.":"Unsupported actions are disabled.";
}
// 選取按鈕，數字為執行順序。
void pick04(int x,int y,int w,const Target& t){
    auto& v=draft.targets;
    auto it=find_if(v.begin(),v.end(),[&](auto& a){return a.uuid==t.uuid;});
    int n=it==v.end()?0:int(it-v.begin()+1);
    act(x,y,w,n?to_string(n):"+",[t,n]{
        auto& a=draft.targets;
        if(n&&n<=int(a.size()))a.erase(a.begin()+n-1);else if(!n){a.push_back(t);refreshOptions04(t.uuid);}
    },n);
}
// 群組與電源控制共用的裝置清單，點 + 依序選取。
void deviceList04(){
    auto p=host04;
    auto items=managed04();
    const auto picked=to_string(draft.targets.size())+" "+tr("selected");
    // 篩選列占用標題的位置，選取數量與清除按鈕移到頁首右側。
    const int end=1000;
    act(end-104,34,104,"Clear",[]{draft.targets.clear();});
    auto count=label(p,end-460,42,(section==0&&draft.id?tr("Edit schedule")+"   /   ":"")+picked,draft.targets.empty()?muted:teal);
    lv_obj_set_width(count,340);lv_obj_set_style_text_align(count,LV_TEXT_ALIGN_RIGHT,0);
    filterList05(items);
    if(items.empty())emptyList05();
    label(p,22,165,"ORDER",muted);label(p,82,165,"DEVICE",muted);label(p,260,165,"GROUP / TAGS",muted);label(p,380,165,"SESSION",muted);
    // 右側是電源動作或群組，清單只占左半部。
    powerHead04(516);
    scrollList06(188,51,int(items.size()),[items](int i,int y){
        auto& t=items[i];y+=4;
        pick04(22,y,48,t);
        deviceRow04(t,y,{},pickSpot);
        deviceCell04(host04,82,y+2,176,t.uuid,t.endpoint,t.account);
        groupCell04(260,y,114,t.uuid);
        bool ok=checkTarget(t).empty();
        sessionCell04(380,y,130,session04(t),ok);
        powerCell04(516,y,84,t,ok);
    },606);
}
const int groupLines=4;
int groupTop=0;
lv_obj_t* groupBox=nullptr;
void drawGroups04(){
    lv_obj_clean(groupBox);
    for(int n=0;n<min(groupLines,int(folders04.size())-groupTop);n++){
        auto& [path,count]=folders04[groupTop+n];
        bool current=path==groupPath;
        auto row=box(groupBox,0,34*n,340,32,current?0x1e4250:n%2?panel:0x192e45,6);
        auto t=label(row,10,7,path,current?teal:ink);
        lv_obj_set_size(t,260,20);lv_label_set_long_mode(t,LV_LABEL_LONG_MODE_DOTS);
        t=label(row,274,7,to_string(count),muted);
        lv_obj_set_width(t,56);lv_obj_set_style_text_align(t,LV_TEXT_ALIGN_RIGHT,0);
        lv_obj_set_clickable(row,true);
        lv_obj_add_event_cb(row,[](lv_event_t* e){
            auto i=size_t(groupTop)+size_t(uintptr_t(lv_event_get_user_data(e)));
            if(i>=folders04.size())return;
            groupPath=folders04[i].first;editing=nullptr;powerDirty=true;
        },LV_EVENT_CLICKED,reinterpret_cast<void*>(uintptr_t(n)));
    }
}
// 輸入欄用深色底、外框與靠左的文字，和按鈕區分。
void field04(int x,int y,int w,string& v,string hint){
    edit04(x,y,w,v,hint);
    auto o=lv_obj_get_child(host04,-1);auto t=lv_obj_get_child(o,0);
    bool active=editing==&v;
    lv_obj_set_style_bg_color(o,lv_color_hex(prefs::color(0x0a1525)),0);
    lv_obj_set_style_border_width(o,1,0);
    lv_obj_set_style_border_color(o,lv_color_hex(prefs::color(active?teal:0x385875)),0);
    lv_obj_set_style_text_color(t,lv_color_hex(prefs::color(ink)),0);
    lv_obj_set_width(t,w-24);lv_obj_set_style_text_align(t,LV_TEXT_ALIGN_LEFT,0);
    lv_label_set_long_mode(t,LV_LABEL_LONG_MODE_DOTS);lv_obj_center(t);
}
// 滑鼠停在既有群組上時，滾輪捲動該清單。
bool overGroups04(){
    if(!powerPanel||section!=1||!groupBar::events)return false;
    lv_indev_t* in=nullptr;
    while((in=lv_indev_get_next(in)))if(lv_indev_get_type(in)==LV_INDEV_TYPE_POINTER){
        lv_point_t p;lv_area_t a;
        lv_indev_get_point(in,&p);lv_obj_get_coords(groupBox,&a);
        if(p.x>=a.x1&&p.x<=a.x2+16&&p.y>=a.y1&&p.y<=a.y2)return true;
    }
    return false;
}
void renderGroups(){
    auto p=host04;
    deviceList04();
    const int x=622,w=356,half=172;
    label(p,x,150,"Existing groups",ink);
    auto total=label(p,x+w-126,150,"DEVICES",muted);
    lv_obj_set_width(total,100);lv_obj_set_style_text_align(total,LV_TEXT_ALIGN_RIGHT,0);
    listGroups04();
    groupBox=box(p,x,170,340,136,panel,0);
    groupBar::top=groupTop;
    groupBar::create(p,x+w-8,170,134,int(folders04.size()),groupLines,[]{groupTop=groupBar::top;drawGroups04();});
    groupTop=groupBar::top;groupBar::events=groupBar::track!=nullptr;
    drawGroups04();
    if(folders04.empty())lv_obj_set_width(label(p,x,178,"No groups yet. Enter a path below and assign devices.",muted),w);
    // 上半部指派選取的裝置，下半部管理整個群組。
    box(p,x,312,w,1,0x36546c,0);
    line04(x,318,w,tr("Select devices with +, then assign"));
    field04(x,344,w,groupPath,"Group path, e.g. Lab/Rack1");
    field04(x,390,w,tags04,"Tags, optional");
    act(x,436,half,"Add to group",[]{
        if(draft.targets.empty())throw runtime_error(tr("Select devices with + on the left first."));
        if(groupPath.empty())throw runtime_error(tr("Enter a group path, for example Lab/Rack1."));
        if(!access09::pathOK(groupPath))throw runtime_error(tr("Group paths use letters, numbers, spaces and _ - . with / between levels."));
        listGroups04();
        bool fresh=none_of(folders04.begin(),folders04.end(),[](auto& f){return f.first==groupPath;});
        int count=0;
        for(auto& t:draft.targets)if(devices.count(t.uuid)){assignGroup(t.uuid,{groupPath,tags04});count++;}
        groups=getGroups();
        powerMessage=tr(fresh?"Group created":"Added to group")+"   "+groupPath+"   /   "+to_string(count);
    },true);
    act(x+w-half,436,half,"Remove from group",[]{
        if(draft.targets.empty())throw runtime_error(tr("Select devices with + on the left first."));
        int count=0;
        for(auto& t:draft.targets){
            auto a=groups.find(t.uuid);
            if(a==groups.end()||a->second.group.empty())continue;
            assignGroup(t.uuid,{"",a->second.tags});count++;
        }
        groups=getGroups();powerMessage=tr("Removed from group")+"   /   "+to_string(count);
    });
    act(x,482,w,"Select matching",[]{
        draft.targets.clear();
        for(auto& t:managed04()){
            auto a=groups[t.uuid];
            if((groupPath.empty()||a.group==groupPath||a.group.find(groupPath+"/")==0)&&
                (tags04.empty()||(","+a.tags+",").find(","+tags04+",")!=string::npos))draft.targets.push_back(t);
        }
        navigate04(0);
    });
    box(p,x,532,w,1,0x36546c,0);
    line04(x,542,w,tr("Manage the path above"));
    field04(x,568,208,newName,"New path");
    act(x+216,568,140,"Rename",[]{
        if(newName.empty())throw runtime_error("Enter a new group path.");
        moveGroup(groupPath,newName);groups=getGroups();groupPath=newName;
    });
    line04(x,618,208,tr("Subgroups are included. Devices and tags are kept."),muted,38);
    act(x+216,614,140,"Detach group",[]{moveGroup(groupPath,"");groups=getGroups();});
    line04(0,702,740,tr("Select devices in order, then open Power control. Ctrl+A clears a field."),muted);
}
// 狀態訊息的顏色，操作失敗時改用警示色。
int tone04(const string& text){
    for(const char* start:{"Skipped","Rejected","Unknown"})if(text.find("   /   "+string(start)+": ")!=string::npos)return 0xffbb76;
    return !text.empty()&&text==failure04?0xffbb76:teal;
}
// 立即執行時，依目前的電源狀態提醒會被略過的動作。
string mismatch04(const Target& t){
    if(offer04(t,draft.action)==Offer04::No)return "This device does not support the action, so it will be skipped.";
    auto it=lastPower.find(t.uuid);
    if(mode04||it==lastPower.end()||draft.action=="BMC Reset")return "";
    if(it->second=="Off"&&draft.action!="On")return "Host is off, so this will be skipped. Choose On instead.";
    return it->second=="On"&&draft.action=="On"?"Host is already on, so this will be skipped.":"";
}
void renderPower(){
    auto p=host04;
    if(reviewing){
        line04(22,108,956,tr("Review")+"   /   "+tr(draft.action)+"   /   "+tr(modes[mode04])+(draft.due?"   /   "+dateText(draft.due):""));
        line04(22,138,956,tr("May interrupt service or cause data loss.")+"   "+tr("Gap between devices (seconds)")+": "+gap04+"   /   "+tr("DEVICES")+": "+to_string(draft.targets.size()),0xffbb76);
        label(p,22,165,"ORDER",muted);label(p,94,165,"DEVICE",muted);label(p,390,165,"STATUS",muted);
        scrollList06(188,51,int(draft.targets.size()),[all=draft.targets](int i,int y){
            auto& t=all[i];y+=4;
            line04(22,y+11,60,to_string(i+1));
            deviceCell04(host04,94,y+2,280,t.uuid,t.endpoint,t.account);
            auto problem=checkTarget(t);
            auto skipped=problem.empty()?mismatch04(t):"";
            if(problem.empty()&&skipped.empty()&&draft.action=="BMC Reset"&&options04.count(t.uuid)&&options04[t.uuid].found.forced)
                skipped="This BMC only offers a forced restart.";
            line04(390,y+11,588,tr(!skipped.empty()?skipped:problem.empty()?"Check capabilities at dispatch":problem),skipped.empty()?muted:0xffbb76);
        });
        act(0,690,120,"Edit",[]{navigate04(0);});
        edit04(132,690,200,confirm04,"Type YES");
        act(344,690,260,draft.due?"Confirm schedule":"Confirm and run",[]{sensitive09('p',approve04);},true);
        return;
    }
    const bool solo=!single04.empty();
    if(solo)soloPower04();else deviceList04();
    const int x=622,w=356,half=172;
    if(!access09::user.can('p')){label(p,x,165,"Power controls restricted",muted);return;}
    for(int i=0;i<8;i++){
        bool on=offered04(actions[i]);
        auto o=lv_obj_get_parent(act(x+(w-half)*(i%2),160+46*(i/2),half,actions[i],[i]{draft.action=actions[i];},draft.action==actions[i]));
        if(!on){lv_obj_add_state(o,LV_STATE_DISABLED);lv_obj_set_style_opa(o,LV_OPA_40,0);}
    }
    line04(x,342,w,tr(offerNote04()),muted,20);
    label(p,x,370,"Timing   /   local time",muted);
    const int modeX[]={0,108,190,280},modeW[]={104,78,86,76};
    for(int i=0;i<4;i++)if(i||!draft.id)act(x+modeX[i],394,modeW[i],modes[i],[i]{
        mode04=i;if(when04.empty())when04=dateText(time(nullptr)+300);
    },mode04==i);
    if(mode04)edit04(x,440,w,when04,"YYYY-MM-DD HH:MM:SS");
    if(solo)act(x,554,w,"Next: review",review04,true);
    else{
        label(p,x,500,"Gap between devices (seconds)",muted);
        edit04(x+w-90,488,90,gap04,"0");
        act(x,554,100,"New",[]{draft={};mode04=0;gap04="5";when04.clear();});
        act(x+112,554,w-112,"Next: review",review04,true);
    }
    line04(x,602,w,tr("Choosing an action does not run it. Press Next: review, then type YES."),muted,66);
    if(!solo)line04(0,702,740,tr("Select devices in execution order. Ctrl+A clears the active field."),muted);
}
bool canSchedule04(){return access09::user.can('p')&&access09::user.global();}
// 新增與編輯都在電源控制頁進行，這裡檢視、暫停與刪除。
void renderSchedules(){
    auto p=host04;
    vector<Schedule> items;
    for(auto& [id,j]:plans)items.push_back(j);
    act(838,30,162,"New schedule",newPlan04,true);
    filterPlans05(items);
    line04(0,680,740,tr("Pause before editing. To resume, review and confirm again. A running batch must be stopped separately."),muted,42);
    const char* heads[]={"TIME","REPEAT","ACTION","DEVICES","STATUS"};
    const int x[]={22,200,300,460,560},w[]={170,90,150,90,106};
    for(int i=0;i<5;i++)label(p,x[i],165,heads[i],muted);
    if(plans.empty())label(p,22,211,"No schedules yet. Click New schedule to create one.",teal);
    else if(items.empty())label(p,22,211,"No matching schedules. Reset the filters.",muted);
    if(!items.empty())scrollList06(188,51,int(items.size()),[items](int i,int y){
        const int x[]={22,200,300,460,560},w[]={170,90,150,90,106};
        auto j=items[i];y+=4;
        const string cells[]={dateText(j.due),tr(modes[j.repeat+1]),tr(j.action),to_string(j.targets.size()),tr(j.enabled?"Active":"Paused")};
        for(int k=0;k<5;k++)line04(x[k],y+11,w[k],cells[k],k<4?ink:j.enabled?teal:muted);
        act(676,y,166,j.enabled?"Pause":"Edit / enable",[j]()mutable{
            if(!j.enabled){editJob(j);return;}
            j.enabled=false;savePlan(j);plans[j.id]=j;stamp(j,"Paused");
        });
        if(!j.enabled)act(852,y,126,"Delete",[j]{
            removePlan(j.id);plans.erase(j.id);if(draft.id==j.id){draft={};mode04=0;}
            stamp(j,"Deleted");
        });
    });
}
void renderPage04(){
    const bool power=section==0,planning=section==2,remote=section==7,inventory=section==8,leds=section==9;
    const bool grouping=section==1,events=section==4,config=section==5,firmware=section==6;
    const bool allowed=planning?canSchedule04():access09::user.can(power||remote||inventory||leds?'v':grouping?'g':events?'v':config?'c':firmware?'f':'a');
    host04=box(powerPanel,0,0,1000,800,0x091626,0);
    lv_obj_align(host04,LV_ALIGN_CENTER,raised04?0:railWidth11()/2,0);
    const bool solo=!single04.empty();
    auto back=allowed||raised04?back04():function<void()>{};
    // 沒有側欄時返回鍵與標題對齊裝置畫面，返回鍵超出內容左側，因此放在整個面板上。
    const int left=raised04?106:back?140:0;
    if(back){
        auto page=host04;
        if(raised04)host04=powerPanel;
        act(raised04?60:0,28,raised04?162:124,LV_SYMBOL_LEFT "   "+tr("Back"),back,false,false);
        host04=page;
    }
    label(host04,left,24,power?"Power control":inventory?"Inventory":leds?"Locator LED":planning?"Schedules":remote?"Remote console":grouping?"Groups":events?"Events":config?"Configuration":firmware?"Firmware":"Audit",ink,28);
    if(solo&&(power||events))line04(left,64,860,displayName(devices.at(single04))+"   /   "+devices.at(single04).node.endpoint,muted);
    else if(power)label(host04,left,64,tr(scope.lab?"Simulator":"Management")+"   /   "+tr("Commands run in the selected order after confirmation."),muted);
    else if(config)label(host04,left,64,tr(scope.lab?"Simulator":"Management")+"   /   "+tr("One change at a time, reviewed before it is sent."),muted);
    else if(!firmware)label(host04,left,64,inventory?"Read-only. Read from the BMC and not saved.":leds?"Light the LED to find a device in the rack. Changes are sent at once.":planning?"Schedules run only while this application stays open.":remote?scope.lab?"HTML5 console, virtual media and one-time boot source.":"Open the BMC web page in your browser to use its remote console.":grouping?"For batch actions, filters and limiting account access.":events?"Click a row to show the full text.":"Click an outcome to show the full text below.",muted);
    else if(allowed)label(host04,left,64,note07(),muted);
    box(host04,0,88,1000,578,panel);
    if(!allowed)label(host04,22,125,"Access denied for this role or group.",muted,20);
    else if(lostSolo04())renderLost04();
    else if(power)renderPower();
    else if(planning)renderSchedules();
    else if(inventory)render15();
    else if(leds)renderLed16();
    else if(remote)render08();
    else if(grouping)renderGroups();
    else if(events)renderEvents();
    else if(config)renderConfig();
    else if(firmware)render07();
    else renderAudit();
    auto page=host04;
    line04(0,757,runs.empty()?1000:750,events?lang10::say(eventStatus):config||remote?say06(powerMessage):lang10::say(powerMessage),tone04(events?eventStatus:powerMessage));
    if(!runs.empty())act(770,747,230,"Stop pending",[]{for(auto& r:runs)r.cancel=true;});
    if(events)eventDialogs();
    else if(section==3&&!clearing04.empty())clearAuditCard();
    host04=page;
}
void render04(){
    powerDirty=false;listBar::events=groupBar::events=false;lv_obj_clean(powerPanel);handlers.clear();listBox06=nullptr;
    host04=powerPanel;listsPower04=false;
    arrange11();
    renderPage04();
    if(listsPower04)drawnPower04=powerKey04();
}
// 滑鼠按住時不重畫，否則按鈕被換掉，放開後就收不到點擊。
bool pointerDown04(){
    lv_indev_t* in=nullptr;
    while((in=lv_indev_get_next(in)))
        if(lv_indev_get_type(in)==LV_INDEV_TYPE_POINTER&&lv_indev_get_state(in)==LV_INDEV_STATE_PRESSED)return true;
    return false;
}
void tickPower(){
    static time_t last=0;
    try{
        auto now=time(nullptr);
        if(last!=now){
            last=now;scheduleTick(now);
            if(powerPanel&&section==4&&!testing){
                bool quiet=quietNotices();
                if(quiet!=quiet05){quiet05=quiet;powerDirty=true;}
            }
            if(powerPanel&&listsPower04&&powerKey04()!=drawnPower04)powerDirty=true;
        }
        // 收合或展開側欄後重新對齊。
        static int side=0;
        if(side!=railWidth11()){side=railWidth11();powerDirty=true;}
        poll06();tick07();pollSupport07();poll15();tickInstall07();poll08();pollSupport08();pollBoot08();if(!update07.id&&!work06.valid()&&!remotePanel.work.valid()&&!support08.write.valid())pumpPower();
        followPower();pollOptions04();
        if(powerPanel&&powerDirty&&!(listBar::events&&listBar::held)&&!groupBar::held&&!menuOpen05()&&!pointerDown04())render04();
    }catch(const exception& e){
        for(auto& r:runs)r.cancel=true;
        powerMessage=e.what();powerDirty=true;
    }
}
