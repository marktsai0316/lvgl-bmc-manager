struct Feed {
    future<EventBatch> worker;
    long long next=0,poll=0;
    string state="Connecting",endpoint,user;
};
map<string,Feed> feeds;
lv_obj_t* eventBadge=nullptr;
string eventTerm,eventGroup,eventStatus="Sign in to start receiving events.";
bool sound05=false,desktop05=true;
int level05=0,age05=0;
vector<string> openedEvent; // 正在查看全文的事件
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
    return "{\"device\":"+quote05(endpoint,true)+",\"severity\":"+quote05(e.level,true)+",\"message\":"+quote05(e.message,true)+"}";
}
int accept05(const string& id,const EventBatch& batch){
    int count=0;
    for(auto& e:batch.entries){
        if(!saveNotice(id,e,nowMs()))continue;
        count++;summaryDirty111=true;
        string summary=(e.level=="OK"?"Recovered":e.level)+"   "+devices.at(id).node.endpoint;
        if(eventBadge)lv_label_set_text(eventBadge,((e.level=="OK"?string("Recovered"):e.level)+"\n"+devices.at(id).node.endpoint).c_str());
        if(access09::user.can('a')&&!testing&&!scope.lab&&externalEnabled()){
            if(outbound.size()<100)outbound.push_back(eventPayload(devices.at(id).node.endpoint,e));
            else eventStatus="Delivery queue full. Event saved locally.";
        }
        if(!testing&&desktop05)desktopNotice(summary+"   "+e.message,sound05);
    }
    if(powerPanel&&section==4&&!editing)powerDirty=true;
    return count;
}
void sensorEvents05(const string& id,const Samples& old,const Samples& batch,long long ms){
    EventBatch changes;
    for(auto& s:batch){
        auto prev=find_if(old.begin(),old.end(),[&](auto& p){return p.id==s.id;});
        string level=s.state();
        if(level=="Unknown"||!s.measured()||(prev==old.end()?level=="OK":prev->state()==level))continue;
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
    return eventRows(eventTerm,eventGroup,levels05[level05],since05(),count,skip);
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
    string name="events-"+to_string(nowMs())+(json?".json":".csv");
    ofstream out(filesystem::u8path(exportDir+name),ios::binary);
    out.exceptions(ios::failbit|ios::badbit);
    vector<string> names={"id","received_ms","device","severity","source","message","acknowledged","notify","created","origin","uuid"};
    if(json)out<<"[\n";
    else for(size_t i=0;i<names.size();i++)out<<names[i]<<(i+1==names.size()?"\r\n":",");
    int total=0;
    auto since=since05();
    for(;;){
        auto block=eventRows(eventTerm,eventGroup,levels05[level05],since,250,total);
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
    eventStatus=to_string(total)+" records saved to "+name;
}
void eventCard(){
    auto shade=box(powerPanel,0,0,lv_pct(100),lv_pct(100),0,0);
    lv_obj_set_style_bg_color(shade,lv_color_hex(0x030915),0);
    lv_obj_set_style_bg_opa(shade,LV_OPA_70,0);
    lv_obj_set_clickable(shade,true);
    auto card=box(powerPanel,220,180,840,400,panel,16);
    lv_obj_set_clickable(card,true);
    lv_obj_set_style_border_color(card,lv_color_hex(prefs::color(0x36546c)),0);
    lv_obj_set_style_border_width(card,1,0);
    auto& r=openedEvent;
    label(card,28,24,"Event details",ink,20);
    label(card,28,68,r[2]+"   /   "+r[3]+"   /   "+r[4],r[3]=="Critical"?0xff8c88:r[3]=="Warning"?0xffbe68:r[3]=="OK"?teal:muted);
    label(card,28,98,tr("Event time")+"   "+(r[8].empty()?"-":eventTime05(r))+"        "+tr("Received")+"   "+dateText(stoll(r[1])/1000),muted);
    box(card,28,132,782,1,0x36546c,0);
    // 訊息超過可見高度時可捲動。
    auto view=box(card,28,148,782,170,panel,0);
    lv_obj_set_scrollable(view,true);lv_obj_set_scroll_dir(view,LV_DIR_VER);
    auto text=label(view,0,0,r[5]);
    lv_obj_set_width(text,762);lv_label_set_long_mode(text,LV_LABEL_LONG_MODE_WRAP);
    act(900,520,130,"Close",[]{openedEvent.clear();},true);
}
// 以捲軸瀏覽，offset04 是第一列的索引。捲動時只重畫看得到的列。
const int eventLines=9,eventX[]={8,164,324,416,494,1066};
lv_obj_t *eventBox=nullptr,*eventPager=nullptr;
LogRows shownEvents;
int total05=0;
void eventRow(lv_event_t* e,bool ack){
    auto i=reinterpret_cast<uintptr_t>(lv_event_get_user_data(e));
    if(i>=shownEvents.size())return;
    editing=nullptr;powerDirty=true;
    if(!ack){openedEvent=shownEvents[i];return;}
    try{acknowledge(shownEvents[i][0]);eventStatus="Acknowledged locally. Device log unchanged.";}
    catch(const exception& ex){eventStatus=ex.what();}
}
void drawEvents(){
    try{shownEvents=filtered05(eventLines,offset04);}
    catch(const exception& ex){eventStatus=ex.what();return;}
    lv_obj_clean(eventBox);
    for(int i=0;i<int(shownEvents.size());i++){
        auto& r=shownEvents[i];
        auto data=reinterpret_cast<void*>(uintptr_t(i));
        auto row=box(eventBox,0,51*i,1180,46,i%2?panel:0x192e45,6);
        lv_obj_set_clickable(row,true);
        lv_obj_add_event_cb(row,[](lv_event_t* e){eventRow(e,false);},LV_EVENT_CLICKED,data);
        // 每列只顯示一行，過長時以「…」結尾，點選後顯示全文。
        auto line=[&](int column,int width,string s,int color){
            for(char& c:s)if(static_cast<unsigned char>(c)<32)c=' ';
            auto t=label(row,eventX[column],15,s,color);
            lv_obj_set_size(t,width,22);lv_label_set_long_mode(t,LV_LABEL_LONG_MODE_DOTS);
        };
        line(0,150,eventTime05(r),ink);
        line(1,150,r[2],ink);
        line(2,84,r[3],r[3]=="Critical"?0xff8c88:r[3]=="Warning"?0xffbe68:r[3]=="OK"?teal:muted);
        line(3,70,r[4],muted);
        line(4,560,r[5],ink);
        if(r[6]=="1")label(row,eventX[5]+2,15,"Reviewed",teal);
        else if(r[3]=="Warning"||r[3]=="Critical")
            lv_obj_add_event_cb(lv_obj_get_parent(button(row,eventX[5],3,110,"Ack",[](lv_event_t*){})),
                [](lv_event_t* e){eventRow(e,true);},LV_EVENT_CLICKED,data);
        else label(row,eventX[5]+2,15,"-",muted);
    }
    lv_label_set_text(eventPager,total05?(to_string(offset04+1)+" - "+to_string(offset04+int(shownEvents.size()))+"   /   "+to_string(total05)).c_str():"");
}
void renderEvents(){
    auto p=powerPanel;
    edit04(48,104,302,eventTerm,"Search message / device");
    edit04(360,104,212,eventGroup,"Group path");
    act(584,104,128,levels05[level05],[]{level05=(level05+1)%5;offset04=0;});
    act(724,104,126,ages05[age05],[]{age05=(age05+1)%3;offset04=0;});
    act(862,104,114,"Reset",[]{eventTerm.clear();eventGroup.clear();level05=age05=offset04=0;});
    act(988,104,110,"CSV",[]{export05(false);});
    act(1110,104,116,"JSON",[]{export05(true);});
    string names[]={"EVENT TIME","DEVICE","SEVERITY","SOURCE","MESSAGE","REVIEW"};
    for(int i=0;i<6;i++)label(p,42+eventX[i],169,names[i],muted);
    label(p,620,169,"Click a row to show the full text.",muted);
    total05=eventCount(eventTerm,eventGroup,levels05[level05],since05());
    if(!total05)label(p,50,236,"No matching events. Sign in from Discovery or reset the filters.",muted);
    eventBox=box(p,42,195,1180,454,panel,0);
    eventPager=label(p,932,701,"",muted);
    lv_obj_set_width(eventPager,302);lv_obj_set_style_text_align(eventPager,LV_TEXT_ALIGN_RIGHT,0);
    listBar::top=offset04;
    listBar::create(p,1229,195,454,total05,eventLines,[]{offset04=listBar::top;drawEvents();});
    offset04=listBar::top;listBar::events=listBar::track!=nullptr;
    drawEvents();
    act(32,688,160,desktop05?"Desktop on":"Desktop off",[]{desktop05=!desktop05;if(!desktop05)sound05=false;},desktop05);
    act(204,688,148,sound05?"Sound on":"Sound off",[]{sound05=!sound05;if(sound05)desktop05=true;},sound05);
    int sse=0,poll=0,other=0;
    for(auto& [id,d]:devices)if(d.events){
        auto& state=feeds[id].state;
        if(state=="SSE")sse++;else if(state=="Polling")poll++;else other++;
    }
    label(p,382,701,"SSE   "+to_string(sse)+"      Polling   "+to_string(poll)+"      Pending / offline   "+to_string(other)+(!scope.lab&&externalEnabled()?"   External on":""),muted);
    if(!openedEvent.empty())eventCard();
}
