// 硬體清單頁。結果只留在記憶體，離開後再回來仍顯示上次讀取的內容。
struct HardwareView {
    Target target;
    hw::Report found;
    bool ready=false;
    time_t at=0;
    int filter=0,top=0;
    future<hw::Report> task;
} hardware15;
atomic_bool stop15{false};
const char* filters15[]={"All","Processor","Memory","Drive","Network","Power supply","Other"};
bool match15(const hw::Item& i,int filter){
    if(!filter)return true;
    bool listed=any_of(begin(filters15)+1,end(filters15)-1,[&](auto f){return i.kind==f;});
    return filter==6?!listed:i.kind==filters15[filter];
}
void read15(const Target& t){
    auto& v=hardware15;
    if(v.task.valid())throw runtime_error("Request in progress");
    if(!permitted09('v',t.uuid))throw runtime_error("Access denied for this role or group.");
    auto problem=checkTarget(t);
    if(!problem.empty())throw runtime_error(problem);
    auto call=devices.at(t.uuid).hardware;
    if(!call)throw runtime_error("Sign in again");
    v.target=t;v.ready=false;v.filter=v.top=0;stop15=false;powerMessage.clear();
    v.task=async(launch::async,[call]{return call(stop15);});
}
void leave15(){
    stop15=true;hardware15.target={};hardware15.ready=false;offset04=0;powerMessage.clear();
}
void poll15(){
    auto& v=hardware15;
    if(!v.task.valid()||v.task.wait_for(chrono::seconds(0))!=future_status::ready)return;
    string message;
    try{
        auto found=v.task.get();
        if(!stop15){v.found=move(found);v.ready=true;v.at=time(nullptr);}
    }catch(const exception& e){message=e.what();}
    powerDirty=true;
    if(stop15)return;
    if(section==8)powerMessage=message;
    if(!v.ready)v.target={};
}
const int lines15=8;
vector<const hw::Item*> shown15;
lv_obj_t *box15=nullptr,*pager15=nullptr;
void draw15(){
    lv_obj_clean(box15);
    int total=int(shown15.size()),top=hardware15.top;
    for(int n=0;n<min(lines15,total-top);n++){
        auto& i=*shown15[top+n];
        auto row=box(box15,0,54*n,940,52,n%2?panel:0x192e45,6);
        auto put=[&](int x,int y,int w,const string& s,int color){
            auto t=label(row,x,y,s,color);
            lv_obj_set_size(t,w,20);lv_label_set_long_mode(t,LV_LABEL_LONG_MODE_DOTS);
        };
        auto shown=[](const string& s){return s.empty()?string("-"):s;};
        put(10,7,190,i.name,ink);put(10,27,190,tr(i.kind),muted);
        put(210,7,230,shown(i.model),i.model.empty()?muted:ink);put(210,27,230,i.maker,muted);
        put(450,16,220,shown(i.detail),i.detail.empty()?muted:ink);
        put(680,16,160,shown(i.serial),i.serial.empty()?muted:ink);
        // OK 的翻譯是按鈕用的「確定」，健康狀態保留原文。
        put(850,16,84,i.health=="OK"?"OK":i.health.empty()?i.state.empty()?"-":tr(i.state):tr(i.health),i.health=="OK"?teal:i.health=="Critical"?0xff818a:i.health.empty()?muted:0xffc467);
        lv_obj_set_clickable(row,true);
        lv_obj_add_event_cb(row,[](lv_event_t* e){
            auto at=size_t(hardware15.top)+size_t(uintptr_t(lv_event_get_user_data(e)));
            if(at>=shown15.size())return;
            auto& i=*shown15[at];
            powerMessage=i.name;
            for(auto& s:{i.maker,i.model,i.detail,i.serial})if(!s.empty())powerMessage+=" / "+s;
            powerDirty=true;
        },LV_EVENT_CLICKED,reinterpret_cast<void*>(uintptr_t(n)));
    }
    lv_label_set_text(pager15,total?(to_string(top+1)+" - "+to_string(min(total,top+lines15))+"   /   "+to_string(total)).c_str():"");
}
void render15(){
    auto p=host04;
    auto& v=hardware15;
    auto it=devices.find(v.target.uuid);
    if(it==devices.end()||it->second.node.endpoint!=v.target.endpoint||!permitted09('v',v.target.uuid)){
        chooseDevice04("Open",[](const Target& t){read15(t);});return;
    }
    act(0,690,130,"Devices",leave15);
    line04(22,106,956,displayName(it->second)+" / "+v.target.endpoint+(v.ready?" / "+dateText(v.at):""),teal);
    if(!v.ready){label(p,22,170,"Reading the hardware inventory...",ink,20);return;}
    act(140,690,170,"Read again",[]{read15(hardware15.target);});
    auto& all=v.found.items;
    if(v.found.partial)line04(326,702,480,tr("Some items could not be read."),0xffbb76);
    if(all.empty()){label(p,22,170,v.found.partial?"The hardware inventory could not be read.":"The BMC lists no hardware.",muted,20);return;}
    // 只列出這台裝置有的類別。
    for(int i=0,x=22;i<7;i++){
        auto count=count_if(all.begin(),all.end(),[&](auto& e){return match15(e,i);});
        if(!count)continue;
        act(x,130,132,tr(filters15[i])+"  "+to_string(count),[i]{hardware15.filter=i;hardware15.top=0;},v.filter==i,false);
        x+=137;
    }
    const char* heads[]={"DEVICE","MODEL","DETAILS","SERIAL NUMBER","STATUS"};
    const int x[]={32,232,472,702,872};
    for(int i=0;i<5;i++)label(p,x[i],184,heads[i],muted);
    shown15.clear();
    for(auto& e:all)if(match15(e,v.filter))shown15.push_back(&e);
    box15=box(p,22,208,940,54*lines15,panel,0);
    pager15=label(p,820,702,"",muted);
    listBar::top=v.top;
    listBar::create(p,970,208,54*lines15-2,int(shown15.size()),lines15,[]{hardware15.top=listBar::top;draw15();});
    v.top=listBar::top;listBar::events=listBar::track!=nullptr;
    draw15();
}
