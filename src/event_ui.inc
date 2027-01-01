namespace dash11 {void style112(lv_obj_t*);}
struct Feed {
    future<EventBatch> worker;
    long long next=0,poll=0;
    string state="Connecting",endpoint,user;
};
map<string,Feed> feeds;
lv_obj_t* eventBadge=nullptr;
string eventTerm,eventGroup,eventStatus="Sign in to start receiving events.";
bool sound05=false,desktop05=true;
bool quiet05=false; // Windows 專注輔助已開啟
int level05=0,age05=0;
vector<string> openedEvent; // 正在查看全文的事件
lv_obj_t* menus05[4]={}; // 群組、嚴重度、事件時間與裝置的下拉選單
lv_obj_t* valueMenu06=nullptr; // 裝置設定的新值
string eventDevice;       // 只顯示這台裝置的 UUID，空白為全部
vector<string> ids05;     // 裝置選單各選項的 UUID
const string levels05[]={"All","Critical","Warning","OK","Info"};
const string ages05[]={"All time","24 hours","1 hour"};
const long long ageMs05[]={0,86400000,3600000};
string quote05(string,bool);
deque<string> outbound;
future<bool> sending;
void tickDelivery(){
    if(sending.valid()){
        if(sending.wait_for(chrono::seconds(0))!=future_status::ready)return;
        if(!sending.get()){eventStatus="External delivery failed. Check settings and TLS.";powerDirty=true;}
    }
    if(outbound.empty())return;
    sending=async(launch::async,deliverNotice,outbound.front(),false);
    outbound.pop_front();
}
string eventPayload(const string& endpoint,const Notice& e){
    return "{\"device\":"+quote05(endpoint,true)+",\"severity\":"+quote05(e.level,true)+",\"message\":"+quote05(lang10::clip(e.message,800),true)+"}";
}
// 感測器事件的訊息由程式產生，結尾是狀態。BMC 提供的訊息保留原文。
string message05(const string& source,const string& text){
    auto cut=text.rfind("   ");
    return source!="Sensor"||cut==string::npos?text:text.substr(0,cut+3)+lang10::level(text.substr(cut+3));
}
int accept05(const string& id,const EventBatch& batch){
    int count=0;
    for(auto& e:batch.entries){
        if(!saveNotice(id,e,nowMs()))continue;
        count++;summaryDirty111=true;
        auto level=tr(e.level=="OK"?"Recovered":e.level),&endpoint=devices.at(id).node.endpoint;
        if(eventBadge)lv_label_set_text(eventBadge,(level+"\n"+endpoint).c_str());
        if(access09::user.can('a')&&!testing&&!scope.lab&&externalEnabled()){
            if(outbound.size()<100)outbound.push_back(eventPayload(devices.at(id).node.endpoint,e));
            else eventStatus="Delivery queue full. Event saved locally.";
        }
        if(!testing&&desktop05)desktopNotice(level+"   "+endpoint+"   "+message05(e.source,e.message),sound05);
    }
    if(powerPanel&&section==4&&!editing)powerDirty=true;
    return count;
}
// 空的風扇插槽也會回報 Absent，只有原本有讀值的風扇才算異常。主機關機時風扇可能一併消失，不通知。
bool fanLost05(const Sensor& prev,const Sensor& now,const string& power){
    auto state=prev.state();
    return now.fixed=="Absent"&&(now.unit=="RPM"||prev.unit=="RPM")&&power!="Off"&&(state=="OK"||state=="Warning"||state=="Critical");
}
void sensorEvents05(const string& id,const Samples& old,const Samples& batch,long long ms){
    EventBatch changes;
    for(auto& s:batch){
        auto prev=find_if(old.begin(),old.end(),[&](auto& p){return p.id==s.id;});
        string level=s.state();
        if(prev!=old.end()&&fanLost05(*prev,s,batch.power)){
            changes.entries.push_back({"sensor:"+s.id+":"+to_string(ms),"sensor:"+s.id,"Warning",s.name+"   Absent","Sensor",""});
            continue;
        }
        if(level=="Unknown"||!s.measured()||(prev==old.end()?level=="OK":prev->state()==level))continue;
        // 恢復只對應先前記錄過的異常，避免單獨出現 OK。
        if(level=="OK"){auto last=lastLevel(id,"sensor:"+s.id);if(last!="Warning"&&last!="Critical")continue;}
        changes.entries.push_back({"sensor:"+s.id+":"+to_string(ms),"sensor:"+s.id,level,s.name+"   "+level,"Sensor",""});
    }
    if(!changes.entries.empty())accept05(id,changes);
}
void tickFeeds(){
    if(testing)return;
    auto now=queueMs();
    static long long cleanup=0;
    try{
        tickDelivery();
        if(access09::user.can('a')&&now>=cleanup){cleanup=now+3600000;cleanEvents(nowMs());}
        int busy=0;
        for(auto& [id,f]:feeds){
            if(!f.worker.valid())continue;
            if(f.worker.wait_for(chrono::seconds(0))!=future_status::ready){busy++;continue;}
            auto batch=f.worker.get();
            auto it=devices.find(id);
            if(it==devices.end()||!it->second.events||it->second.node.endpoint!=f.endpoint||it->second.user!=f.user)continue;
            f.state=batch.stream?"SSE":batch.polled?"Polling":"Unavailable";
            if(!batch.stream)f.poll=now+30000;
            f.next=batch.stream?now+1500:f.poll;
            accept05(id,batch);
        }
        for(auto& [id,d]:devices){
            if(!d.events)continue;
            auto& f=feeds[id];
            if(busy>=4||f.worker.valid()||now<f.next)continue;
            bool due=now>=f.poll;
            if(due)f.poll=now+30000;
            f.endpoint=d.node.endpoint;f.user=d.user;
            f.worker=async(launch::async,d.events,true,due);
            busy++;
        }
    }catch(const exception& e){eventStatus=e.what();}
}
long long since05(){return age05?nowMs()-ageMs05[age05]:0;}
// 以本機時區顯示。裝置時鐘異常而超出可換算的範圍時，照裝置回報的內容顯示。
string eventTime05(const vector<string>& r){
    auto t=stoll(r[11]);
    return t>0&&t<32503680000LL?dateText(t):r[8];
}
LogRows filtered05(int count,int skip){
    return eventRows(eventTerm,eventGroup,levels05[level05],since05(),count,skip,eventDevice);
}
string quote05(string s,bool json){
    string out="\"";
    auto start=s.find_first_not_of(" \r\n\t");
    if(!json&&start!=string::npos&&string("=+-@").find(s[start])!=string::npos)out+="'";
    for(unsigned char c:s){
        if(c=='"')out+=json?"\\\"":"\"\"";
        else if(json&&c=='\\')out+="\\\\";
        else if(c<32){if(json){char b[8];snprintf(b,sizeof b,"\\u%04x",int(c));out+=b;}else out+=' ';}
        else out+=c;
    }
    return out+"\"";
}
void export05(bool json){
    access09::require('m');
    auto name=prefs::exportFile(exportDir,"events-"+to_string(nowMs())+(json?".json":".csv"));
    auto out=prefs::openExport(name);
    vector<string> names={"id","received_ms","device","severity","source","message","acknowledged","notify","created","origin","uuid"};
    if(json)out<<"[\n";
    else for(size_t i=0;i<names.size();i++)out<<names[i]<<(i+1==names.size()?"\r\n":",");
    int total=0;
    auto since=since05();
    for(;;){
        auto block=eventRows(eventTerm,eventGroup,levels05[level05],since,250,total,eventDevice);
        if(block.empty())break;
        for(auto& row:block){
            if(json)out<<(total?",\n{":"{");
            for(size_t i=0;i<names.size();i++){
                if(i)out<<",";
                if(json)out<<quote05(names[i],true)<<":";
                out<<quote05(row[i],json);
            }
            out<<(json?"}":"\r\n");total++;
        }
    }
    if(json)out<<"\n]\n";
    out.close();
    eventStatus="Records saved: "+to_string(total)+"   /   "+name;
}
// 對話框置中，之後加入的元件以對話框為準。
lv_obj_t* overlay05(int w,int h){
    auto shade=box(powerPanel,0,0,lv_pct(100),lv_pct(100),0,0);
    lv_obj_set_style_bg_color(shade,lv_color_hex(0x030915),0);
    lv_obj_set_style_bg_opa(shade,LV_OPA_70,0);
    lv_obj_set_clickable(shade,true);
    auto card=host04=box(powerPanel,0,0,w,h,panel,16);
    lv_obj_align(card,LV_ALIGN_CENTER,railWidth11()/2,0);
    lv_obj_set_clickable(card,true);
    lv_obj_set_style_border_color(card,lv_color_hex(prefs::color(0x36546c)),0);
    lv_obj_set_style_border_width(card,1,0);
    return card;
}
// 清除清單中的事件。開啟確認視窗時固定條件與範圍，之後收到的事件不會一併清除。
struct ClearRequest {
    string term,group,level,device;
    long long since=0,last=0;
    int count=0;
};
ClearRequest clear05;
bool clearOpen05(){return clear05.count>0||!clearing04.empty();}
void closeClear05(){clear05={};clearing04.clear();}
string filters05(bool shown=false){
    auto text=shown?lang10::level(levels05[level05])+" / "+tr(ages05[age05]):levels05[level05]+" / "+ages05[age05];
    if(!eventTerm.empty())text+=" / "+eventTerm;
    if(!eventGroup.empty())text+=" / "+eventGroup;
    if(!eventDevice.empty())text+=" / "+deviceName04(eventDevice);
    return text;
}
void openClear05(){
    access09::require('a');
    auto since=since05(),last=newestEvent();
    clear05={eventTerm,eventGroup,levels05[level05],eventDevice,since,last,eventCount(eventTerm,eventGroup,levels05[level05],since,eventDevice)};
    if(!clear05.count)eventStatus="No matching events to clear.";
}
void clearNow05(const ClearRequest& c,const string& filters){
    int n=clearEvents(c.term,c.group,c.level,c.since,c.last,c.device);
    offset04=0;summaryDirty111=true;powerDirty=true;
    eventStatus=to_string(n)+" events cleared from this list. BMC logs unchanged.";
    logPower(0,{"","-","-"},"Clear events",to_string(n)+" events / "+filters);
}
void readAll05(){
    int n=readEvents(eventTerm,eventGroup,levels05[level05],since05(),newestEvent(),eventDevice);
    summaryDirty111=true;powerDirty=true;
    eventStatus=n?to_string(n)+" events marked as read. BMC logs unchanged.":"No unread warnings or critical events match.";
    if(n)logPower(0,{"","-","-"},"Mark events read",to_string(n)+" events / "+filters05());
}
void clearCard(){
    auto card=overlay05(640,300);
    label(card,28,24,"Clear events from this list?",ink,20);
    auto scope=label(card,28,70,to_string(clear05.count)+"   /   "+filters05(true),0xffbe68);
    lv_obj_set_size(scope,584,20);lv_label_set_long_mode(scope,LV_LABEL_LONG_MODE_DOTS);
    auto text=label(card,28,106,"Clears events matching the current filters on this computer only. BMC logs, sensor history and audit records are kept. This cannot be undone here.",muted);
    lv_obj_set_width(text,584);lv_label_set_long_mode(text,LV_LABEL_LONG_MODE_WRAP);
    act(280,236,150,"Cancel",[]{closeClear05();});
    act(442,236,170,"Clear",[]{
        auto request=clear05;auto filters=filters05();
        closeClear05();
        sensitive09('a',[request,filters]{clearNow05(request,filters);});
    },true);
}
void eventCard(){
    auto card=overlay05(840,400);
    auto& r=openedEvent;
    label(card,28,24,"Event details",ink,20);
    label(card,28,68,lang10::clip(deviceName04(r[10]),40)+"   /   "+r[2]+"   /   "+lang10::level(r[3])+"   /   "+tr(r[4]),r[3]=="Critical"?0xff8c88:r[3]=="Warning"?0xffbe68:r[3]=="OK"?teal:muted);
    label(card,28,98,tr("Event time")+"   "+(r[8].empty()?"-":eventTime05(r))+"        "+tr("Received")+"   "+dateText(stoll(r[1])/1000),muted);
    box(card,28,132,782,1,0x36546c,0);
    // 訊息超過可見高度時可捲動。
    auto view=box(card,28,148,782,170,panel,0);
    lv_obj_set_scrollable(view,true);lv_obj_set_scroll_dir(view,LV_DIR_VER);
    auto text=label(view,0,0,message05(r[4],r[5]));
    lv_obj_set_width(text,762);lv_label_set_long_mode(text,LV_LABEL_LONG_MODE_WRAP);
    act(680,340,130,"Close",[]{openedEvent.clear();},true);
}
// 以捲軸瀏覽，offset04 是第一列的索引。捲動時只重畫看得到的列。
const int eventLines=9,eventX[]={8,160,312,392,460,860};
lv_obj_t *eventBox=nullptr,*eventPager=nullptr;
LogRows shownEvents;
int total05=0;
void eventRow(lv_event_t* e,bool ack){
    auto i=reinterpret_cast<uintptr_t>(lv_event_get_user_data(e));
    if(i>=shownEvents.size())return;
    editing=nullptr;powerDirty=true;closeMenus05();
    if(!ack){openedEvent=shownEvents[i];return;}
    try{acknowledge(shownEvents[i][0]);eventStatus="Marked as read here. Device log unchanged.";}
    catch(const exception& ex){eventStatus=ex.what();}
}
void drawEvents(){
    try{shownEvents=filtered05(eventLines,offset04);}
    catch(const exception& ex){eventStatus=ex.what();return;}
    lv_obj_clean(eventBox);
    for(int i=0;i<int(shownEvents.size());i++){
        auto& r=shownEvents[i];
        auto data=reinterpret_cast<void*>(uintptr_t(i));
        auto row=box(eventBox,0,51*i,964,46,i%2?panel:0x192e45,6);
        lv_obj_set_clickable(row,true);
        lv_obj_add_event_cb(row,[](lv_event_t* e){eventRow(e,false);},LV_EVENT_CLICKED,data);
        // 每列只顯示一行，過長時以「…」結尾，點選後顯示全文。
        auto line=[&](int column,int width,string s,int color){
            for(char& c:s)if(static_cast<unsigned char>(c)<32)c=' ';
            auto t=label(row,eventX[column],15,s,color);
            lv_obj_set_size(t,width,22);lv_label_set_long_mode(t,LV_LABEL_LONG_MODE_DOTS);
        };
        line(0,150,eventTime05(r),ink);
        deviceCell04(row,eventX[1],5,146,r[10],r[2]);
        line(2,72,lang10::level(r[3]),r[3]=="Critical"?0xff8c88:r[3]=="Warning"?0xffbe68:r[3]=="OK"?teal:muted);
        line(3,64,tr(r[4]),muted);
        line(4,392,message05(r[4],r[5]),ink);
        if(r[6]=="1")label(row,eventX[5]+2,15,"Marked read",teal);
        else if(r[3]=="Warning"||r[3]=="Critical")
            lv_obj_add_event_cb(lv_obj_get_parent(button(row,eventX[5],3,98,"Mark read",[](lv_event_t*){})),
                [](lv_event_t* e){eventRow(e,true);},LV_EVENT_CLICKED,data);
        else label(row,eventX[5]+2,15,"-",muted);
    }
    lv_label_set_text(eventPager,total05?(to_string(offset04+1)+" - "+to_string(offset04+int(shownEvents.size()))+"   /   "+to_string(total05)).c_str():"");
}
// 選單展開時先不重繪，避免收到新事件時選單被關閉。
bool menuOpen05(){
    return (valueMenu06&&lv_dropdown_is_open(valueMenu06))||(section==3||section==4||listFilters05.count(section))&&any_of(begin(menus05),end(menus05),[](auto o){return o&&lv_dropdown_is_open(o);});
}
void closeMenus05(){
    for(auto o:menus05)if(o)lv_dropdown_close(o);
    if(valueMenu06)lv_dropdown_close(valueMenu06);
}
// 選項較多時，以滾輪捲動展開的選單。
void scrollMenu05(int turns){
    auto roll=[&](lv_obj_t* o){
        if(o&&lv_dropdown_is_open(o))lv_obj_scroll_by_bounded(lv_dropdown_get_list(o),0,turns*60,LV_ANIM_OFF);
    };
    for(auto o:menus05)roll(o);
    roll(valueMenu06);
}
// shown 是收合時顯示的文字，空白時顯示選取的選項。
void menu05(int i,int x,int w,const vector<string>& options,int selected,string shown=""){
    auto o=menus05[i]=lv_dropdown_create(host04);
    lv_obj_set_pos(o,x,104);lv_obj_set_size(o,w,40);
    dash11::style112(o);
    if(auto list=lv_dropdown_get_list(o))lv_obj_set_style_text_font(list,lang10::font(14),0);
    string text;
    for(auto& s:options)text+=(text.empty()?"":"\n")+s;
    lv_dropdown_set_options(o,text.c_str());lv_dropdown_set_selected(o,selected);
    // 文字過長時截短，避免蓋住箭頭。
    lv_dropdown_set_text(o,fit05(shown.empty()?options[selected]:shown,w-50).c_str());
    auto data=reinterpret_cast<void*>(uintptr_t(i));
    lv_obj_add_event_cb(o,[](lv_event_t*){editing=nullptr;powerDirty=true;},LV_EVENT_CLICKED,nullptr);
    lv_obj_add_event_cb(o,[](lv_event_t* e){
        auto j=reinterpret_cast<uintptr_t>(lv_event_get_user_data(e));
        int n=int(lv_dropdown_get_selected(static_cast<lv_obj_t*>(lv_event_get_current_target(e))));
        const bool audit=section==3;
        auto it=listFilters05.find(section);
        auto list=it==listFilters05.end()?nullptr:&it->second;
        if(j==1)(list?list->state:audit?auditKind:level05)=n;
        else if(j==2)(list?list->power:audit?auditAge:age05)=n;
        else if(j==3)(list?list->device:audit?auditDevice:eventDevice)=n<int(ids05.size())?ids05[n]:"";
        else (list?list->group:audit?auditGroup:eventGroup)=n&&n<=int(folders04.size())?folders04[n-1].first:"";
        offset04=0;powerDirty=true;
    },LV_EVENT_VALUE_CHANGED,data);
    lv_obj_add_event_cb(o,[](lv_event_t* e){
        auto& slot=menus05[reinterpret_cast<uintptr_t>(lv_event_get_user_data(e))];
        if(slot==lv_event_get_current_target(e))slot=nullptr;
    },LV_EVENT_DELETE,data);
}
// 群組與裝置選單，各頁共用。
void deviceMenus05(string& group,string& device){
    listGroups04();
    vector<string> options{tr("All groups")};
    int chosen=0;
    for(auto& f:folders04){if(f.first==group)chosen=int(options.size());options.push_back(f.first);}
    if(!chosen)group.clear(); // 群組已不存在
    // 路徑過長時保留結尾，較容易分辨。
    menu05(0,420,170,options,chosen,options[chosen].size()>15&&chosen?lang10::tail(options[chosen],14):"");
    // 選項依名稱排序並附上端點，同名的裝置也能分辨。
    vector<pair<string,string>> named;
    for(auto& [id,d]:devices)named.push_back({displayName(d)+"   "+d.node.endpoint,id});
    sort(named.begin(),named.end());
    options={tr("All devices")};ids05={""};chosen=0;
    for(auto& [text,id]:named){
        if(id==device)chosen=int(ids05.size());
        ids05.push_back(id);options.push_back(text);
        for(char& c:options.back())if(static_cast<unsigned char>(c)<32)c=' ';
    }
    if(!chosen)device.clear(); // 裝置已移除
    menu05(3,222,190,options,chosen,chosen?deviceName04(device):"");
}
string lower05(string s){
    for(char& c:s)if(c>='A'&&c<='Z')c+='a'-'A';
    return s;
}
// 裝置符合選取的裝置與群組，群組包含子群組。
bool inFilter05(const ListFilter05& f,const string& uuid){
    if(!f.device.empty()&&uuid!=f.device)return false;
    if(f.group.empty())return true;
    auto it=groups.find(uuid);
    return it!=groups.end()&&(it->second.group==f.group||it->second.group.rfind(f.group+"/",0)==0);
}
string words05(const Target& t){
    auto it=groups.find(t.uuid);
    return deviceName04(t.uuid)+"\n"+t.endpoint+"\n"+t.account+"\n"+t.uuid+"\n"+(it==groups.end()?"":it->second.group+"\n"+it->second.tags);
}
// 裝置清單的篩選列，樣式與事件頁相同。只留下符合條件的裝置。
void filterList05(vector<Target>& items){
    auto& f=listFilters05.at(section);
    edit04(14,104,200,f.term,"Search device / tag");
    deviceMenus05(f.group,f.device);
    menu05(1,598,150,{tr("All sessions"),tr("Ready"),tr("Not ready")},f.state);
    menu05(2,756,130,{tr("All power"),tr("On"),tr("Off"),tr("Unknown")},f.power);
    act(894,104,92,"Reset",[&f]{f={};offset04=0;});
    const auto term=lower05(f.term);
    items.erase(remove_if(items.begin(),items.end(),[&](const Target& t){
        // 電源控制與群組已選取的裝置一律顯示，避免對看不到的裝置送出動作或變更群組。
        if((section==0||section==1)&&any_of(draft.targets.begin(),draft.targets.end(),[&](auto& d){return d.uuid==t.uuid;}))return false;
        if(!inFilter05(f,t.uuid))return true;
        const bool ready=checkTarget(t).empty();
        if(f.state&&ready!=(f.state==1))return true;
        // 未登入時無法得知電源狀態，歸為未知。
        const string power=ready?lastPower[t.uuid]:"";
        if(f.power&&(power=="On"?1:power=="Off"?2:3)!=f.power)return true;
        return lower05(words05(t)).find(term)==string::npos;
    }),items.end());
}
// 排程的篩選列。任一目標裝置符合裝置與群組條件就保留。
void filterPlans05(vector<Schedule>& items){
    auto& f=listFilters05.at(2);
    edit04(14,104,200,f.term,"Search device / action");
    deviceMenus05(f.group,f.device);
    vector<string> options{tr("All actions")};
    for(auto a:actions)options.push_back(tr(a));
    menu05(1,598,150,options,f.state);
    menu05(2,756,130,{tr("Any status"),tr("Active"),tr("Paused")},f.power);
    act(894,104,92,"Reset",[&f]{f={};offset04=0;});
    const auto term=lower05(f.term);
    items.erase(remove_if(items.begin(),items.end(),[&](const Schedule& j){
        if(f.state&&j.action!=actions[f.state-1])return true;
        if(f.power&&j.enabled!=(f.power==1))return true;
        if((!f.device.empty()||!f.group.empty())&&none_of(j.targets.begin(),j.targets.end(),[&](auto& t){return inFilter05(f,t.uuid);}))return true;
        string all=j.action+"\n"+tr(j.action)+"\n"+dateText(j.due);
        for(auto& t:j.targets)all+="\n"+words05(t);
        return lower05(all).find(term)==string::npos;
    }),items.end());
}
void emptyList05(){
    if(devices.empty())label(host04,22,211,"Sign in from Discovery first.",teal);
    else label(host04,22,211,listFilters05.count(section)?"No matching devices. Reset the filters.":"No managed devices",muted);
}
void renderEvents(){
    auto p=host04;
    const bool solo=!single04.empty(); // 單機管理固定為該裝置
    edit04(14,104,solo?574:200,eventTerm,"Search message / device");
    if(!solo)deviceMenus05(eventGroup,eventDevice);
    // OK 與清單的嚴重度欄寫法相同，不翻譯。
    menu05(1,598,150,{tr("All severities"),tr("Critical"),tr("Warning"),"OK",tr("Info")},level05);
    menu05(2,756,130,{tr("All time"),tr("24 hours"),tr("1 hour")},age05);
    act(894,104,92,"Reset",[solo]{eventTerm.clear();eventGroup.clear();if(!solo)eventDevice.clear();level05=age05=offset04=0;});
    const int right=756;
    if(access09::user.can('m'))act(right-188,30,180,"Mark all read",readAll05);
    act(right,30,60,"CSV",[]{export05(false);});
    act(right+68,30,66,"JSON",[]{export05(true);});
    if(access09::user.can('a'))act(right+142,30,102,"Clear",openClear05);
    const char* names[]={"EVENT TIME","DEVICE","SEVERITY","SOURCE","MESSAGE","READ STATE"};
    for(int i=0;i<6;i++)label(p,14+eventX[i],169,names[i],muted);
    total05=eventCount(eventTerm,eventGroup,levels05[level05],since05(),eventDevice);
    if(!total05)label(p,22,236,"No matching events. Sign in from Discovery or reset the filters.",muted);
    eventBox=box(p,14,195,964,454,panel,0);
    eventPager=label(p,698,701,"",muted);
    lv_obj_set_width(eventPager,302);lv_obj_set_style_text_align(eventPager,LV_TEXT_ALIGN_RIGHT,0);
    listBar::top=offset04;
    listBar::create(p,985,195,454,total05,eventLines,[]{offset04=listBar::top;drawEvents();});
    offset04=listBar::top;listBar::events=listBar::track!=nullptr;
    drawEvents();
    if(solo)return; // 通知設定與接收狀態屬於所有裝置
    act(0,688,150,desktop05?"Desktop on":"Desktop off",[]{desktop05=!desktop05;if(!desktop05)sound05=false;},desktop05);
    act(160,688,140,sound05?"Sound on":"Sound off",[]{sound05=!sound05;if(sound05)desktop05=true;},sound05);
    if(quiet05&&desktop05)line04(0,733,1000,tr("Windows Focus assist is on, so notifications may not pop up. Press Win + A to see them."),0xffbe68,20);
    int sse=0,poll=0,other=0;
    for(auto& [id,d]:devices)if(d.events){
        auto& state=feeds[id].state;
        if(state=="SSE")sse++;else if(state=="Polling")poll++;else other++;
    }
    label(p,320,701,"SSE   "+to_string(sse)+"      "+tr("Polling")+"   "+to_string(poll)+"      "+tr("Pending / offline")+"   "+to_string(other)+(!scope.lab&&externalEnabled()?"   "+tr("External on"):""),muted);
}
void eventDialogs(){
    if(!openedEvent.empty())eventCard();
    if(clear05.count>0)clearCard();
}
