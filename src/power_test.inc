// Only reachable in isolated loopback test mode.
for(auto n:report.nodes){
    if(n.endpoint.find("18441")==string::npos&&n.endpoint.find("18442")==string::npos)continue;
    auto d=authenticate(n,true,"Lab","operator",labCode(),false);
    storeDevice(d);devices[n.uuid]=d;
    assignGroup(n.uuid,{"Lab/Rack1","west,test"});
    draft.targets.push_back({n.uuid,n.endpoint,d.user});
}
if(draft.targets.size()!=2)return 41;
sort(draft.targets.begin(),draft.targets.end(),[](auto& a,auto& b){return a.endpoint<b.endpoint;});
moveGroup("Lab","QA");groups=getGroups();
if(groups.at(draft.targets.front().uuid).group!="QA/Rack1")return 42;
openPower();draft.action="ForceOff";gap04="0";
render04();lv_refr_now(disp);
if(SDL_getenv("BMC_CAPTURE")){
    auto r=SDL_GetRenderer(window);
    auto surface=SDL_CreateRGBSurfaceWithFormat(0,1280,800,32,SDL_PIXELFORMAT_ARGB8888);
    if(!r || !surface || SDL_RenderReadPixels(r,nullptr,SDL_PIXELFORMAT_ARGB8888,
        surface->pixels,surface->pitch) || SDL_SaveBMP(surface,"power.bmp"))return 43;
    SDL_FreeSurface(surface);
}
auto targets=draft.targets;
auto drain=[](){while(!runs.empty()){pumpPower();SDL_Delay(4);}};
review04();render04();
try{approve04();return 44;}catch(const runtime_error&){}
if(!runs.empty())return 45;
confirm04="YES";approve04();drain();render04();
for(auto& t:targets)cout<<t.endpoint<<" "<<lastOutcome[t.uuid]<<endl;
if(lastPower[targets[0].uuid]!="Off"||lastOutcome[targets[1].uuid]!="Skipped: unsupported")return 46;
auto now=time(nullptr);
draft.targets=targets;draft.action="On";mode04=1;when04=dateText(now+60);
review04();confirm04="YES";approve04();render04();
plans=loadPlans();scheduleTick(now+60);drain();scheduleTick(now+61);
if(lastPower[targets[0].uuid]!="On"||plans.begin()->second.enabled||!runs.empty())return 47;
Schedule j{jobId(),"PowerCycle",{targets.front()},now-90,2,0};
plans[j.id]=j;scheduleTick(now);
if(!runs.empty()||plans.at(j.id).due<=now)return 48;
for(string action:{"GracefulRestart","ForceRestart","PowerCycle","Nmi","BMC Reset","GracefulShutdown"}){
    j.id=jobId();j.action=action;enqueue(j);drain();
    cout<<action<<" "<<lastOutcome[targets.front().uuid]<<endl;
}
j.id=jobId();j.action="On";j.targets=targets;j.gap=10;
enqueue(j);
while(runs.front().index==0){pumpPower();SDL_Delay(5);}
if(lastPower[targets[0].uuid]!="On")return 51;
pumpPower();
if(powerWork.valid()||runs.front().index!=1)return 52;
stopQueue();
if(lastOutcome[targets[1].uuid]!="Cancelled")return 53;
j.id=jobId();enqueue(j);stopQueue();
if(advanceDue(now,1,now)<=now)return 54;
initPower();
for(auto& item:plans)if(item.second.enabled)return 49;
#include "event_test.inc"
#include "config_test.inc"
{
    // 稽核清單以捲軸瀏覽，逐列比對資料庫內容。
    navigate04(3);render04();
    int count=powerLogCount();
    auto pager=[]{return string(lv_label_get_text(auditPager));};
    auto all=[&]{return "   /   "+to_string(count);};
    if(count<20||!listBar::events||pager()!="1 - 10"+all()||shownAudit!=powerLogs(0))return 157;
    listBar::move(4);
    if(offset04!=4||pager()!="5 - 14"+all()||shownAudit!=powerLogs(4)||lv_obj_get_child_count(auditBox)!=10)return 158;
    lv_obj_send_event(lv_obj_get_child(lv_obj_get_child(auditBox,2),7),LV_EVENT_CLICKED,nullptr);
    if(powerMessage!=shownAudit[2][5].substr(0,shownAudit[2][5].rfind(" / ")))return 159;
    if(string(lv_label_get_text(lv_obj_get_child(lv_obj_get_child(auditBox,2),0)))!=deviceName04(shownAudit[2][6]))return 186;
    auto& renamed=devices.at(targets.front().uuid);
    renamed.alias=u8"機房 A 第一機櫃 測試用的長名稱 Rack-01-Node-07";
    render04();capture06("audit.bmp");
    if(string(lv_label_get_text(lv_obj_get_child(lv_obj_get_child(auditBox,2),0))).rfind(u8"機房 A",0)!=0)return 186;
    renamed.alias.clear();render04();
    // 重畫後留在原位置，拉到底顯示最舊的紀錄。
    if(offset04!=4)return 160;
    listBar::move(9999);
    if(offset04!=count-10||shownAudit!=powerLogs(count-10)||pager()!=to_string(count-9)+" - "+to_string(count)+all())return 161;
    // 拖曳時不重建頁面，放開後更新筆數。
    listBar::held=true;logPower(jobId(),targets.front(),"Audit scroll","Test");powerDirty=true;tickPower();
    if(totalAudit!=count)return 162;
    listBar::held=false;tickPower();
    if(totalAudit!=count+1)return 163;
    navigate04(2);render04();if(listBar::events)return 164;
}
{
    // 群組頁顯示裝置名稱，優先使用自訂名稱。電源頁使用相同的清單。
    navigate04(1);
    auto& first=devices.at(targets.front().uuid);
    auto kept=first.alias;
    first.alias=u8"機房 A 第一機櫃 測試用的長名稱 Rack-01-Node-07";
    render04();
    auto shows=[](const string& text){
        for(uint32_t i=0;i<lv_obj_get_child_count(host04);i++){
            auto o=lv_obj_get_child(host04,i);
            if(lv_obj_check_type(o,&lv_label_class)&&lv_label_get_text(o)==text)return true;
        }
        return false;
    };
    capture06("groups.bmp");
    {
        // 電源控制、韌體與硬體清單的連線狀態一致，未登入時顯示原因。
        function<bool(lv_obj_t*,const string&)> shows=[&](lv_obj_t* o,const string& s){
            if(lv_obj_check_type(o,&lv_label_class)&&lv_label_get_text(o)==s)return true;
            for(uint32_t i=0;i<lv_obj_get_child_count(o);i++)if(shows(lv_obj_get_child(o,i),s))return true;
            return false;
        };
        int before=section;
        auto& d=devices.at(targets.back().uuid);
        auto keep=d.power;auto nodes=report.nodes;auto state=lastPower[d.node.uuid];
        // 前面的測試已登出裝置，這裡自行準備可用與未登入兩種狀態。
        d.power=[](auto&&...){return PowerResult{};};report.nodes={d.node};lastPower[d.node.uuid]="On";
        leave15();leave07(); // 硬體清單與韌體頁回到選擇裝置的畫面
        bool opened=support07.open;support07.open=true;
        // 遠端主控台在模擬與實機模式的裝置清單也一樣。
        auto consoles=[&](const char* want){
            bool lab=scope.lab,ok=true;
            for(bool mode:{true,false}){
                scope.lab=mode;remotePanel=RemotePanel{};support08.target={};
                navigate04(7);render04();ok=ok&&shows(powerPanel,tr(want))&&!shows(powerPanel,tr("Not signed in"));
                if(!mode)capture06(want==string("Ready")?"remote-session-ready.bmp":"remote-session.bmp");
            }
            scope.lab=lab;return ok;
        };
        // 已納管裝置清單使用相同的內容。
        auto listed=[&](const char* want){
            for(auto& r:dash11::snapshot11())if(r.node.uuid==d.node.uuid)return r.state==want;
            return false;
        };
        if(!listed("Ready"))return 328;
        if(!consoles("Ready"))return 333;
        for(int page:{0,6,8}){navigate04(page);render04();if(!shows(powerPanel,tr("Ready"))||shows(powerPanel,tr("On"))!=(page==0))return 327;}
        navigate04(0);render04();capture06("config-power-ready.bmp");
        d.power=nullptr;
        if(!listed("Skipped: sign in required"))return 328;
        if(!consoles("Skipped: sign in required"))return 333;
        for(int page:{0,6,8}){navigate04(page);render04();if(!shows(powerPanel,tr("Skipped: sign in required"))||shows(powerPanel,tr("Unavailable")))return 327;}
        navigate04(0);render04();capture06("config-power-session.bmp");
        navigate04(6);render04();capture06("config-firmware-session.bmp");
        {
            auto was=dash11::view;
            closePower04();dash11::view=dash11::InventoryView;arrange11();dash11::render();
            capture06("config-managed-session.bmp");
            dash11::view=was;dash11::render();openPower();
        }
        support07.open=opened;
        d.power=keep;report.nodes=nodes;lastPower[d.node.uuid]=state;navigate04(before);render04();
    }
    if(!shows("DEVICE")||!shows(displayName(devices.at(targets.back().uuid))))return 183;
    first.alias=u8"機房 A";render04();
    if(!shows(first.alias)||shows(first.node.name))return 183;
    navigate04(0);render04();capture06("power-list.bmp");
    if(!shows("DEVICE")||!shows(first.alias)||!shows(displayName(devices.at(targets.back().uuid))))return 184;
    first.alias=kept;
}
{
    // 事件與稽核由側欄開啟並保留側欄，切換到其他項目時關閉。
    auto press=[](int i){lv_obj_send_event(dash11::nav[i],LV_EVENT_CLICKED,nullptr);if(powerPanel)render04();else arrange11();};
    auto visible=[](lv_obj_t* o){return !lv_obj_is_hidden(o);};
    closePower04();arrange11();
    press(8);
    if(section!=4||page11()!=8||dash11::painted!=8||!visible(dash11::rail)||visible(dash11::area)||
       lv_obj_get_index(powerPanel)>lv_obj_get_index(dash11::rail))return 194;
    openedEvent=shownEvents.at(0);render04();
    if(!visible(dash11::rail)||lv_obj_get_index(powerPanel)>lv_obj_get_index(dash11::rail))return 194;
    press(12);
    if(section!=3||page11()!=12||dash11::painted!=12||!openedEvent.empty()||!visible(dash11::rail))return 194;
    // 收合側欄後內容仍對齊剩下的空間。
    lv_obj_send_event(lv_obj_get_parent(dash11::foldBtn),LV_EVENT_CLICKED,nullptr);
    render04();lv_obj_update_layout(powerPanel);capture06("audit-folded.bmp");
    if(lv_obj_get_x(host04)!=(1280-1000)/2+38)return 195;
    lv_obj_send_event(lv_obj_get_parent(dash11::foldBtn),LV_EVENT_CLICKED,nullptr);
    press(5);if(page11()!=5||section!=0||dash11::painted!=5||!visible(dash11::rail)||visible(dash11::area))return 195;
    closePower04();arrange11();press(12);press(4);
    if(powerPanel||page11()!=-1||dash11::painted!=4||!visible(dash11::rail)||!visible(dash11::area)||listBar::events)return 196;
    {
        // 既有群組清單含上層群組與裝置數，以捲軸瀏覽，點選後填入路徑。
        auto saved=groups;auto path=groupPath;
        for(auto& [id,d]:devices)groups[id]={id==targets.front().uuid?"Lab/A/B/C/D/E":"Lab/Rack2","web"};
        press(3);groupTop=0;render04();if(!powerPanel||page11()!=3)return 204;
        const vector<pair<string,int>> want={{"Lab",int(devices.size())},{"Lab/A",1},{"Lab/A/B",1},{"Lab/A/B/C",1},{"Lab/A/B/C/D",1},{"Lab/A/B/C/D/E",1},{"Lab/Rack2",int(devices.size())-1}};
        if(folders04!=want||!listBar::events||lv_obj_get_child_count(groupBox)!=5)return 204;
        listBar::move(99);
        if(groupTop!=2||lv_obj_get_child_count(groupBox)!=5)return 205;
        lv_obj_send_event(lv_obj_get_child(groupBox,4),LV_EVENT_CLICKED,nullptr);
        if(groupPath!="Lab/Rack2"||!powerDirty)return 205;
        render04();capture06("groups-list.bmp");
        if(groupTop!=2)return 205;
        groups.clear();render04();
        if(!folders04.empty()||listBar::events||groupTop||lv_obj_get_child_count(groupBox))return 206;
        capture06("groups-empty.bmp");
        // 從畫面新增群組：路徑空白時不寫入，填入後建立，也可將裝置移出。
        groups=getGroups();auto before=groups;auto oldTags=tags04;
        auto tap=[](const string& text){
            for(uint32_t i=0;i<lv_obj_get_child_count(host04);i++){
                auto o=lv_obj_get_child(host04,i);
                if(lv_obj_get_child_count(o)==1&&lv_obj_check_type(lv_obj_get_child(o,0),&lv_label_class)&&
                    lv_label_get_text(lv_obj_get_child(o,0))==text){lv_obj_send_event(o,LV_EVENT_CLICKED,nullptr);render04();return true;}
            }
            return false;
        };
        draft.targets.clear();groupPath.clear();tags04.clear();render04();
        if(!tap("Add to group")||powerMessage.find("Select devices")!=0||tone04(powerMessage)==teal)return 207;
        if(!tap("+")||draft.targets.size()!=1||!tap("Add to group")||powerMessage.find("Enter a group path")!=0)return 207;
        capture06("groups-hint.bmp");
        auto same=[&]{auto now=getGroups();return now.size()==before.size()&&equal(now.begin(),now.end(),before.begin(),[](auto& a,auto& b){return a.first==b.first&&a.second.group==b.second.group&&a.second.tags==b.second.tags;});};
        if(!same())return 208;
        if(!tap("Group path, e.g. Lab/Rack1")||editing!=&groupPath)return 208;
        SDL_Event typed{};typed.type=SDL_TEXTINPUT;SDL_strlcpy(typed.text.text,"New/Rack 9",sizeof typed.text.text);powerKey(typed);render04();
        auto id=draft.targets[0].uuid;
        if(!tap("Add to group")||powerMessage!="Group created   New/Rack 9   /   1"||getGroups().at(id).group!="New/Rack 9")return 209;
        if(none_of(folders04.begin(),folders04.end(),[](auto& f){return f.first=="New/Rack 9"&&f.second==1;}))return 209;
        capture06("groups-added.bmp");
        if(!tap("Add to group")||powerMessage.find("Added to group")!=0)return 209;
        if(!tap("Remove from group")||!getGroups().at(id).group.empty())return 209;
        if(before.count(id))assignGroup(id,before.at(id));
        draft.targets.clear();tags04=oldTags;
        groups=getGroups();groupPath=path;closePower04();arrange11();
        // 監控清單也顯示群組與標籤，沒有群組的裝置顯示橫線。
        auto was=dash11::view;
        groups[id]={"",""};
        dash11::view=dash11::Monitoring;dash11::render();
        for(size_t i=0;i<dash11::visible.size();i++){
            auto& r=dash11::visible[i];auto row=lv_obj_get_child(tableBox,int(i));
            if(r.group!=groups[r.node.uuid].group||r.tags!=groups[r.node.uuid].tags)return 210;
            if(string(lv_label_get_text(lv_obj_get_child(row,1)))!=r.node.name||lv_obj_check_type(lv_obj_get_child(row,3),&lv_label_class)==r.group.empty())return 210;
        }
        capture06("monitoring-groups.bmp");
        groups=getGroups();dash11::view=was;dash11::render();
    }
    // 在群組頁選取的裝置，切換到電源頁後仍保留。
    auto kept=draft.targets;
    draft.targets.clear();press(3);
    if(page11()!=3||section!=1||dash11::painted!=3||!visible(dash11::rail)||visible(dash11::area))return 203;
    draft.targets={targets.back()};press(5);
    if(section!=0||page11()!=5||draft.targets.size()!=1||draft.targets[0].uuid!=targets.back().uuid)return 203;
    draft.targets=kept;closePower04();
    openPower();
}
navigate04(1);render04();moveGroup("QA","");if(!getGroups().begin()->second.group.empty())return 50;
cout<<"power checks passed"<<endl;
break;
