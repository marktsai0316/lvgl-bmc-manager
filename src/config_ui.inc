// 設定流程只保留一台已登入裝置的快照，寫入時重新取得相同資源。
Target target06;
Config06 snapshot06,original06;
future<Config06> work06;
int area06=0,index06=-1;
long long audit06=0;
string proposed06,confirm06,action06;
bool reviewMode06=false;
map<string,string> imported06;
const string areas06[]={"BIOS","Network","Accounts","Time"};
// 以文字輸入的欄位，其餘在允許的值之間切換。
bool typed06(const Option06& r){return r.number||r.text||area06==1||(area06==3&&r.choices.empty());}
string range06(const Option06& r){
    if(r.text)return tr("Length")+" "+to_string(r.low)+" - "+to_string(r.high)+(r.pattern.empty()?"":"   "+tr("Format")+" "+lang10::clip(r.pattern,48));
    return tr("Range")+" "+to_string(r.low)+" - "+to_string(r.high)+(r.step>1?"   "+tr("Step")+" "+to_string(r.step):"");
}
// 與這台電腦相差的分鐘數，四捨五入，避免傳輸時間造成誤差。
long long clockGap06(const string& info){return (llabs(stoll(info))+30)/60;}
string clockNote06(const string& info){
    auto seconds=stoll(info),minutes=clockGap06(info);
    if(!minutes)return tr("Matches this computer");
    string span;
    if(minutes>=1440)span=to_string(minutes/1440)+" "+tr("d")+" ";
    if(minutes>=60)span+=to_string(minutes/60%24)+" "+tr("h")+" ";
    return tr(seconds>0?"Ahead of this computer by":"Behind this computer by")+" "+span+to_string(minutes%60)+" "+tr("min");
}
string clockNote06(const Config06& all){
    for(auto& r:all.rows)if(r.property=="DateTime"&&clockGap06(r.info))return tr("BMC time")+"   "+clockNote06(r.info);
    return "";
}
void reset06(){
    imported06.clear();snapshot06={};original06={};reviewMode06=false;index06=-1;offset04=0;editing=nullptr;
    proposed06.clear();confirm06.clear();powerDirty=true;
}
#include "config_json.inc"
#include "account_rules.h"
#include "account_ui.inc"
// 訊息原文寫入稽核並用來判斷結果，顯示時才翻譯。三個空白之後是已翻譯的補充說明。
string say06(const string& raw){
    auto cut=raw.find("   ");
    auto text=raw.substr(0,cut),rest=cut==string::npos?"":raw.substr(cut);
    if(text.rfind("Rejected: ",0)==0&&tr(text)==text)return tr("The BMC rejected the change.")+"   /   "+text.substr(10)+rest;
    return lang10::say(text)+rest;
}
// BIOS 項目、角色與數值由 BMC 提供，保留原文。
string name06(const Option06& r){return area06==0&&!r.title.empty()?r.title:area06==1||area06==3?tr(r.name):r.name;}
string value06(const Option06& r,const string& v){
    auto shown=r.labels.find(v);
    if(shown!=r.labels.end())return shown->second;
    return area06==2||r.property=="ProtocolEnabled"||v==hostClock06?tr(v):v;
}
string info06(const Option06& r){return r.property=="DateTime"?clockNote06(r.info):area06==2?roleText06(r.info):area06==0?tr(r.info)+(r.number||r.text?"     "+range06(r):""):r.info;}
void open06(){
    if(!powerPanel)openPower();
    dropRead06();navigate04(5);target06={};reset06();area06=0;
    powerMessage="Choose a signed-in device. Changes require review and confirmation.";
}
void check06(){
    if(!permitted09('c',target06.uuid))throw runtime_error("Settings access denied");
    auto problem=checkTarget(target06);
    if(!problem.empty())throw runtime_error(problem);
    if(!devices.at(target06.uuid).configure)throw runtime_error("Sign in again");
    if(work06.valid())throw runtime_error("Request in progress");
}
// 讀取途中離開頁面時停止讀取，結果不再使用。寫入時 audit06 不為 0，不會停止。
shared_ptr<atomic_bool> stopRead06;
list<future<Config06>> dropped06;
void dropRead06(){
    if(!work06.valid()||audit06)return;
    if(stopRead06)*stopRead06=true;
    dropped06.push_back(move(work06));
}
void load06(int area){
    reset06();area06=area;check06();audit06=0;
    powerMessage="Reading settings...";
    auto stop=stopRead06=make_shared<atomic_bool>(false);
    work06=async(launch::async,[call=devices.at(target06.uuid).configure,area,stop]{
        struct Stop{
            Stop(const atomic_bool* flag){stopReading(flag);}
            ~Stop(){stopReading(nullptr);}
        } guard(stop.get());
        return call(area,Option06{},string{});
    });
}
void choose06(int i){
    auto& r=snapshot06.rows.at(i);
    index06=i;reviewMode06=false;confirm06.clear();proposed06.clear();
    auto effective=r.pending.empty()?r.current:r.pending;
    if(imported06.count(r.name))proposed06=imported06.at(r.name);
    else if(r.property=="DateTimeLocalOffset"&&!sameTime06(r.property,localOffset06(),effective))proposed06=localOffset06();
    else if(r.property=="DateTime")proposed06=isoTime06(time(nullptr),zoneSuffix06(r.current));
    else if(typed06(r))proposed06=effective;
    else for(auto& value:r.choices)if(value!=effective){proposed06=value;break;}
    powerMessage="Only the selected field will change.";
    if(r.number||r.text)powerMessage+="   "+range06(r);
}
// NTP 啟用時會覆蓋手動設定的時間。
bool byNtp06(){
    return any_of(snapshot06.rows.begin(),snapshot06.rows.end(),[](auto& r){return r.property=="ProtocolEnabled"&&r.current=="Enabled";});
}
void validate06(){
    check06();
    auto& r=snapshot06.rows.at(index06);
    if(r.etag.empty())throw runtime_error("Read only: resource has no ETag");
    if(r.property=="DateTime"){
        if(byNtp06())throw runtime_error("Disable NTP before setting the BMC time.");
        if(proposed06!=hostClock06)proposed06=clockValue06(proposed06,r.current);
    }else if(area06==3&&!proposed06.empty()){
        proposed06=timeValue06(r.property,proposed06);
        if(sameTime06(r.property,proposed06,r.current))throw runtime_error("Choose a different value");
        if(r.property=="ProtocolEnabled"&&proposed06=="Enabled")for(auto& other:snapshot06.rows)
            if(other.property=="NTPServers"&&other.current.empty()&&other.info.empty())throw runtime_error("Set an NTP server first");
    }
    if(proposed06.empty()||proposed06==(r.pending.empty()?r.current:r.pending))throw runtime_error("Choose a different value");
    if(r.number||r.text){
        auto problem=valueProblem06(r,proposed06);
        if(!problem.empty())throw runtime_error(problem);
    }
    if(!typed06(r)&&find(r.choices.begin(),r.choices.end(),proposed06)==r.choices.end())throw runtime_error("Protected account or unsupported setting");
    if(r.property=="IPv4StaticAddresses"){
        string addr=proposed06;
        if(scope.lab){
            if(addr!="127.0.0.1"&&addr!="127.0.0.2")throw runtime_error("Lab IP must be 127.0.0.1 or 127.0.0.2");
            addr+=target06.endpoint.substr(target06.endpoint.find(':'));
        }else{
            auto ip=parseScope(addr+"/32").first;
            if(ip<launchScope.first||ip-launchScope.first>=launchScope.count)throw runtime_error("Outside the current management range");
        }
        for(auto& n:report.nodes)if(n.endpoint==addr)throw runtime_error("Address already discovered");
        for(auto& [id,d]:devices)if(d.node.endpoint==addr)throw runtime_error("Address already managed");
    }
}
void review06(){
    validate06();confirm06.clear();editing=&confirm06;reviewMode06=true;
    powerMessage="Check the device, account and difference. Type APPLY to continue.";
}
void apply06(){
    if(!reviewMode06||confirm06!="APPLY")throw runtime_error("Type APPLY to confirm.");
    validate06();
    if(!runs.empty()||active)throw runtime_error("Wait for discovery or power jobs to finish");
    auto r=snapshot06.rows.at(index06);
    auto id=jobId();
    action06=areas06[area06]+" / "+r.name;
    backup06(target06,area06,original06.rows.empty()?snapshot06:original06,id);
    logPower(id,target06,action06,"Dispatching: "+(r.pending.empty()?r.current:r.pending)+" > "+proposed06);
    work06=async(launch::async,devices.at(target06.uuid).configure,area06,r,proposed06);
    audit06=id;reviewMode06=false;editing=nullptr;confirm06.clear();
    powerMessage="Saved snapshot. Validating and applying...";
}
// 視窗開啟時記下目標，送出時必須仍是同一台裝置。
Target accountTarget06;
void openAccount06(int row){
    check06();
    if(area06!=2||snapshot06.rows.empty()||(row<0&&!snapshot06.accounts.add))throw runtime_error(tr("Reload the account list first."));
    accountTarget06=target06;
    auto device=displayName(devices.at(target06.uuid))+"   /   "+target06.endpoint;
    if(row<0)accountDialog::openAdd(device,snapshot06.accounts);
    else accountDialog::openRemove(device,snapshot06.rows.at(row));
}
// 密碼不經過一般的審核畫面，也不寫入備份與稽核。
void openSecret06(int row){
    check06();
    if(area06!=0||row<0||size_t(row)>=snapshot06.rows.size()||!snapshot06.rows[row].secret)throw runtime_error("Read BIOS first");
    accountTarget06=target06;index06=-1;
    accountDialog::openBios(displayName(devices.at(target06.uuid))+"   /   "+target06.endpoint,snapshot06.rows[row]);
}
void sendSecret06(const Option06& order,const string& value){
    check06();
    if(target06.uuid!=accountTarget06.uuid||target06.endpoint!=accountTarget06.endpoint||target06.account!=accountTarget06.account||
       area06!=0||snapshot06.rows.empty())throw runtime_error("Device changed. Reload.");
    if(!runs.empty()||active)throw runtime_error("Wait for discovery or power jobs to finish");
    auto id=jobId();
    action06=areas06[0]+" / "+order.name;
    backup06(target06,area06,original06.rows.empty()?snapshot06:original06,id);
    logPower(id,target06,action06,"Dispatching: "+string("Password"));
    work06=async(launch::async,devices.at(target06.uuid).configure,area06,order,value);
    audit06=id;index06=-1;editing=nullptr;
    powerMessage="Sending the new password...";
}
void sendAccount06(const Option06& order,const string& value){
    check06();
    if(target06.uuid!=accountTarget06.uuid||target06.endpoint!=accountTarget06.endpoint||target06.account!=accountTarget06.account||
       area06!=2||snapshot06.rows.empty())throw runtime_error("Device changed. Reload.");
    if(!runs.empty()||active)throw runtime_error("Wait for discovery or power jobs to finish");
    auto id=jobId();
    bool removing=order.property=="Delete";
    action06=(removing?"Accounts / Delete ":"Accounts / Add ")+order.name;
    backup06(target06,area06,snapshot06,id);
    logPower(id,target06,action06,"Dispatching: "+order.info);
    work06=async(launch::async,devices.at(target06.uuid).configure,area06,order,value);
    audit06=id;index06=-1;editing=nullptr;
    powerMessage=tr(removing?"Deleting the account...":"Adding the account...");
}
void pollAccount06(){
    auto choice=accountDialog::poll();
    if(choice==accountDialog::Waiting||!powerPanel)return;
    powerDirty=true;
    if(choice==accountDialog::Cancel)return;
    Option06 order=accountDialog::chosen;
    const bool bios=accountDialog::bios;
    string value=bios?accountDialog::password():accountDialog::name(),problem;
    if(bios){
        order.old=accountDialog::oldPassword();
        problem=secretProblem06(order,value);
        if(problem.empty()&&!accountDialog::matches())problem="The passwords do not match.";
    }else if(accountDialog::removing){
        order.property="Delete";
        if(value!=order.name)problem="The account name does not match.";
    }else{
        order.name=value;order.info=accountDialog::role();order.property="Create";
        value=accountDialog::password();
        problem=accountProblem06(snapshot06,order.name,value,order.info);
        if(problem.empty()&&!accountDialog::matches())problem="The passwords do not match.";
    }
    if(!problem.empty()){accountDialog::fail(problem);return;}
    accountDialog::close();
    try{sensitive09('c',[order,value,bios]{bios?sendSecret06(order,value):sendAccount06(order,value);});}
    catch(const exception& e){powerMessage=failure04=e.what();}
}
void poll06(){
    dropped06.remove_if([](auto& f){return f.wait_for(chrono::seconds(0))==future_status::ready;});
    if(!work06.valid()||work06.wait_for(chrono::seconds(0))!=future_status::ready)return;
    auto request=audit06;audit06=0;
    int at=request?offset04:0;
    reset06();offset04=at; // 修改後停在原本的位置
    try{
        auto result=work06.get();
        auto& d=devices.at(target06.uuid);
        if(d.user!=target06.account||d.node.endpoint!=target06.endpoint)throw runtime_error("Device changed. Reload.");
        powerMessage=request||!result.result.empty()?result.result:"Loaded. Select a row to edit.";
        if(request&&action06=="Network / Static IPv4"){
            endSession(d);
        }
        if(!result.newEndpoint.empty()){
            auto replacement=d;replacement.node.endpoint=result.newEndpoint;
            replacement.sample={};replacement.power={};replacement.indicate={};replacement.events={};replacement.configure={};
            storeDevice(replacement);d=move(replacement);
            streams.erase(target06.uuid);feeds.erase(target06.uuid);
            logPower(request,target06,action06,powerMessage);
            target06={};return;
        }
        if(!request&&!result.note.empty())logPower(0,target06,areas06[area06]+" / Read",result.note);
        if(!request||result.keep||result.result.find("Verified")==0)snapshot06=move(result);
    }catch(const exception& e){
        powerMessage=e.what();
        // 讀取失敗也留下紀錄，之後才能查出原因。
        if(!request&&devices.count(target06.uuid))logPower(0,target06,areas06[area06]+" / Read","Failed: "+powerMessage);
    }
    if(request)logPower(request,target06,action06,powerMessage);
    bool added=action06.rfind("Accounts / Add ",0)==0,removed=action06.rfind("Accounts / Delete ",0)==0;
    if(request&&(added||removed)){
        bool good=powerMessage.rfind("Verified",0)==0;
        powerMessage=accountMessage06(powerMessage,removed);
        if(!good)failure04=powerMessage;
    }
    if(request&&powerMessage.rfind("Rejected: ",0)==0&&powerMessage.find(" OldPassword")!=string::npos)
        powerMessage=failure04=tr("The BMC rejected the current BIOS password.")+"   /   "+powerMessage.substr(10);
    // 改時區不會修正走錯的時鐘，寫入後仍有落差時提醒。
    if(request&&area06==3&&powerMessage.rfind("Verified",0)==0){
        auto left=clockNote06(snapshot06);
        if(!left.empty())powerMessage+="   "+left;
    }
    powerDirty=true;
}
void boot113();
// BIOS 設定可能有數百項，以捲軸瀏覽。捲動時只重畫看得到的列。
const int biosLines=9;
lv_obj_t *biosBox=nullptr,*biosPager=nullptr;
void drawBios06(){
    lv_obj_clean(biosBox);
    int total=int(snapshot06.rows.size()),end=min(total,offset04+biosLines);
    for(int i=offset04;i<end;i++){
        auto& r=snapshot06.rows[i];
        auto row=box(biosBox,0,47*(i-offset04),964,42,i==index06?0x1e4250:i%2?panel:0x192e45,6);
        auto cell=[&](int x,int width,const string& text,int color){
            auto t=label(row,x,12,text.empty()?"-":text,color);
            lv_obj_set_size(t,width,20);lv_label_set_long_mode(t,LV_LABEL_LONG_MODE_DOTS);
        };
        cell(8,390,name06(r),ink);
        cell(410,210,value06(r,r.current),ink);
        cell(632,210,imported06.empty()?(r.pending==r.current?"":value06(r,r.pending)):value06(r,imported06.at(r.name)),muted);
        if((r.etag.empty()&&r.action.empty())||!editable06(r)){cell(850,106,tr(r.why.empty()?"Read only":r.why),muted);continue;}
        auto t=button(row,850,2,106,"Edit",[](lv_event_t*){},i==index06);
        lv_obj_add_event_cb(lv_obj_get_parent(t),[](lv_event_t* e){
            auto at=size_t(uintptr_t(lv_event_get_user_data(e)));
            if(at>=snapshot06.rows.size())return;
            editing=nullptr;failure04.clear();closeMenus05();powerDirty=true;
            try{if(snapshot06.rows[at].secret)openSecret06(int(at));else choose06(int(at));}
            catch(const exception& ex){powerMessage=failure04=ex.what();}
        },LV_EVENT_CLICKED,reinterpret_cast<void*>(uintptr_t(i)));
    }
    lv_label_set_text(biosPager,total?(to_string(offset04+1)+" - "+to_string(end)+"   /   "+to_string(total)).c_str():"");
}
void renderBios06(lv_obj_t* p){
    label(p,22,208,"SETTING",muted);label(p,424,208,"CURRENT",muted);label(p,646,208,imported06.empty()?"PENDING":"IMPORTED",muted);
    biosBox=box(p,14,231,964,420,panel,0);
    biosPager=label(p,768,701,"",muted);
    lv_obj_set_width(biosPager,226);lv_obj_set_style_text_align(biosPager,LV_TEXT_ALIGN_RIGHT,0);
    listBar::top=offset04;
    listBar::create(p,985,231,418,int(snapshot06.rows.size()),biosLines,[]{offset04=listBar::top;drawBios06();});
    offset04=listBar::top;listBar::events=listBar::track!=nullptr;
    drawBios06();
}
// 新值以下拉選單挑選，選項順序與 BMC 提供的相同。
void valueList06(int x,int y,int w){
    auto& r=snapshot06.rows.at(index06);
    string text;
    for(auto& value:r.choices){
        auto shown=value06(r,value);
        replace(shown.begin(),shown.end(),'\n',' ');
        text+=(text.empty()?"":"\n")+shown;
    }
    auto at=find(r.choices.begin(),r.choices.end(),proposed06);
    auto o=valueMenu06=lv_dropdown_create(host04);
    lv_obj_set_pos(o,x,y);lv_obj_set_size(o,w,40);
    dash11::style112(o);
    lv_obj_set_style_text_font(lv_dropdown_get_list(o),lang10::font(14),0);
    lv_dropdown_set_options(o,text.c_str());
    lv_dropdown_set_selected(o,at==r.choices.end()?0:uint32_t(at-r.choices.begin()));
    // 文字過長時截短，避免蓋住箭頭。
    lv_dropdown_set_text(o,fit05(value06(r,proposed06),w-50).c_str());
    lv_obj_add_event_cb(o,[](lv_event_t*){editing=nullptr;powerDirty=true;},LV_EVENT_CLICKED,nullptr);
    lv_obj_add_event_cb(o,[](lv_event_t* e){
        auto n=lv_dropdown_get_selected(static_cast<lv_obj_t*>(lv_event_get_current_target(e)));
        if(index06<0||size_t(index06)>=snapshot06.rows.size())return;
        auto& options=snapshot06.rows[index06].choices;
        if(n<options.size())proposed06=options[n];
        failure04.clear();powerDirty=true;
    },LV_EVENT_VALUE_CHANGED,nullptr);
    lv_obj_add_event_cb(o,[](lv_event_t* e){
        if(valueMenu06==lv_event_get_current_target(e))valueMenu06=nullptr;
    },LV_EVENT_DELETE,nullptr);
}
// 以捲軸瀏覽的清單，每列由 row 以當時的 host04 繪製，捲動時只重畫看得到的列。width 可縮小，把右側留給其他控制項。
const int configLines=9;
lv_obj_t *listBox06=nullptr,*listPager06=nullptr;
function<void(int,int)> listRow06;
deque<function<void()>> listActions06; // 清單內的按鈕，重畫清單時不影響頁面其他按鈕
int listStep06=0;
void drawList06(){
    lv_obj_clean(listBox06);
    listActions06.clear();
    // 交換不會移動既有項目，頁面其他按鈕記住的位址仍有效。
    handlers.swap(listActions06);
    auto page=host04;host04=listBox06;
    int end=min(listBar::total,listBar::top+configLines);
    for(int i=listBar::top;i<end;i++)listRow06(i,listStep06*(i-listBar::top));
    host04=page;
    handlers.swap(listActions06);
    lv_label_set_text(listPager06,listBar::total?(to_string(listBar::top+1)+" - "+to_string(end)+"   /   "+to_string(listBar::total)).c_str():"");
}
void scrollList06(int y,int step,int count,function<void(int,int)> row,int width=982){
    listBox06=box(host04,0,y,width,step*configLines,panel,0);
    listPager06=label(host04,768,701,"",muted);
    lv_obj_set_width(listPager06,226);lv_obj_set_style_text_align(listPager06,LV_TEXT_ALIGN_RIGHT,0);
    listRow06=move(row);listStep06=step;
    listBar::top=offset04;
    listBar::create(host04,width+3,y,step*configLines-7,count,configLines,[]{offset04=listBar::top;drawList06();});
    offset04=listBar::top;listBar::events=listBar::track!=nullptr;
    drawList06();
}
void renderConfig(){
    auto p=host04;
    if(work06.valid()){label(p,22,130,say06(powerMessage),teal,20);return;}
    if(target06.uuid.empty()){
        auto items=managed04();
        filterList05(items);
        label(p,22,165,"DEVICE",muted);label(p,266,165,"GROUP / TAGS",muted);label(p,450,165,"SESSION",muted);powerHead04(676);
        if(items.empty())emptyList05();
        scrollList06(188,51,int(items.size()),[items](int i,int y){
            auto& t=items[i];y+=4; // 上方留給未登入裝置的底色
            deviceRow04(t,y,[t]{target06=t;load06(0);});
            deviceCell04(host04,22,y+2,236,t.uuid,t.endpoint,t.account);
            groupCell04(266,y,174,t.uuid);
            bool ok=checkTarget(t).empty();
            sessionCell04(450,y,216,session04(t),ok);
            powerCell04(676,y,108,t,ok);
            if(ok)act(792,y,186,"Configure",[t]{target06=t;load06(0);},true);
        });
        return;
    }
    auto it=devices.find(target06.uuid);
    line04(22,reviewMode06?112:101,reviewMode06?590:956,(it==devices.end()?target06.uuid:lang10::clip(displayName(it->second),24))+" / "+target06.endpoint+" / "+target06.account,teal);
    if(reviewMode06){
        line04(628,112,350,target06.uuid,muted);
        auto& r=snapshot06.rows.at(index06);
        label(p,22,166,tr("Review")+"   /   "+tr(areas06[area06]),ink,28);
        line04(22,221,956,r.path,muted);
        line04(22,259,956,name06(r)+(name06(r)!=r.name&&area06==0?"   ("+r.name+")":"")+"     "+info06(r));
        int y=0;
        if(r.text){
            // 文字可能較長，各占一列並完整顯示，才能逐字核對。
            y=300;
            const string& proposed=proposed06;
            for(auto& [name,value]:initializer_list<pair<const char*,const string&>>{{"CURRENT",r.current},{"PENDING",r.pending},{"PROPOSED",proposed}}){
                bool next=&value==&proposed;
                string shown=value.empty()?"-":value;
                label(p,22,y,name,next?teal:muted);
                auto t=label(p,150,y,shown,next?teal:ink);
                lv_point_t size;
                lv_text_get_size(&size,shown.c_str(),lang10::font(14),0,0,828,LV_TEXT_FLAG_NONE);
                int height=clamp(int(size.y),17,52);
                lv_obj_set_size(t,828,height);lv_label_set_long_mode(t,LV_LABEL_LONG_MODE_DOTS);
                y+=max(36,height+1);
            }
        }else{
        label(p,22,320,"CURRENT",muted);label(p,346,320,"PENDING",muted);label(p,670,320,"PROPOSED",teal);
        line04(22,360,308,value06(r,r.current));line04(346,360,308,r.pending.empty()?"-":value06(r,r.pending));line04(670,360,308,value06(r,proposed06),teal);
        }
        auto effect=label(p,22,max(426,y+2),area06==0?"Writes pending BIOS settings only. No restart will be sent. A wrong value can prevent the host from starting.":area06==1?
            "Connection may be lost. Verify address availability and ensure local recovery access.":r.property=="DateTime"?
            "The BMC clock will jump. Sessions may end, and existing log times will not change.":area06==3?
            "BMC services may restart briefly. A new offset does not correct a wrong clock, NTP does.":"Changing account access may interrupt management sessions.",0xffbb76);
        lv_obj_set_width(effect,956);
        label(p,22,487,"A local snapshot and an audit entry will be saved. Type APPLY to confirm.",muted);
        act(22,548,160,"Edit",[]{
            reviewMode06=false;confirm06.clear();
            if(proposed06==hostClock06)choose06(index06);
        });
        edit04(212,548,218,confirm06,"Type here");
        act(462,548,246,"Apply one change",[]{sensitive09('c',apply06);},true);
        return;
    }
    for(int i=0;i<4;i++)act(22+120*i,126,116,areas06[i],[i]{load06(i);},area06==i);
    act(506,126,132,"Boot once",boot113);
    label(p,22,175,tr(snapshot06.title.empty()?areas06[area06]:snapshot06.title),ink,20);
    if(area06==0&&!snapshot06.rows.empty()&&imported06.empty()){
        act(660,126,154,"Export JSON",[]{exportBios06();});
        act(820,126,158,"Compare JSON",compareBios06);
    }
    if(area06==2&&snapshot06.accounts.add)act(792,126,186,"Add account",[]{openAccount06(-1);},true);
    if(area06==0)renderBios06(p);
    else{
        label(p,22,208,"SETTING",muted);label(p,270,208,"CURRENT",muted);label(p,512,208,"DETAILS",muted);
        scrollList06(231,47,int(snapshot06.rows.size()),[](int i,int y){
            auto p=host04;
            auto& r=snapshot06.rows[i];
            if(i==index06)box(p,14,y,968,40,0x1e4250,6);
            line04(22,y+11,238,name06(r));line04(270,y+11,area06==3&&r.property!="DateTime"&&r.info.empty()?560:230,r.current.empty()?"-":value06(r,r.current),ink,22);
            line04(512,y+11,310,info06(r),r.property=="DateTime"&&clockGap06(r.info)?0xffbb76:muted);
            if(r.property=="DateTime"&&(r.etag.empty()||byNtp06()))label(p,850,y+11,r.etag.empty()?"Read only":"Set by NTP",muted);
            else if(r.property=="DateTime"){
                act(830,y,70,"Sync",[i]{choose06(i);proposed06=hostClock06;review06();});
                act(906,y,72,"Edit",[i]{choose06(i);},i==index06);
            }else if(r.etag.empty()||(!typed06(r)&&r.choices.empty()))label(p,850,y+11,"Protected",muted);
            else if(area06==2){
                act(830,y,70,"Edit",[i]{choose06(i);},i==index06);
                act(906,y,72,"Delete",[i]{openAccount06(i);});
            }else act(846,y,132,"Edit",[i]{choose06(i);},i==index06);
        });
    }
    act(0,690,240,"Reload",[]{load06(area06);});
    if(index06>=0){
        if(typed06(snapshot06.rows.at(index06)))edit04(250,690,284,proposed06,"Enter new value");
        else valueList06(250,690,284);
        act(544,690,196,"Next: review",review06,true);
    }
}
