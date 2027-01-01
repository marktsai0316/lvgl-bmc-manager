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
if(lastPower[targets[0].uuid]!="Off"||lastOutcome[targets[1].uuid]!="Skipped: unsupported; available: On, GracefulShutdown, GracefulRestart")return 46;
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
    if(count<20||!listBar::events||pager()!="1 - 9"+all()||shownAudit!=powerLogs(0))return 157;
    listBar::move(4);
    if(offset04!=4||pager()!="5 - 13"+all()||shownAudit!=powerLogs(4)||lv_obj_get_child_count(auditBox)!=9)return 158;
    lv_obj_send_event(lv_obj_get_child(lv_obj_get_child(auditBox,2),6),LV_EVENT_CLICKED,nullptr);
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
    if(offset04!=count-9||shownAudit!=powerLogs(count-9)||pager()!=to_string(count-8)+" - "+to_string(count)+all())return 161;
    // 拖曳時不重建頁面，放開後更新筆數。
    listBar::held=true;logPower(jobId(),targets.front(),"Audit scroll","Test");powerDirty=true;tickPower();
    if(totalAudit!=count)return 162;
    listBar::held=false;tickPower();
    if(totalAudit!=count+1)return 163;
    {
        // 篩選條件與資料庫內容一致，結果分類不重複也不遺漏。
        auto choose=[](int i,int n){lv_dropdown_set_selected(menus05[i],n);lv_obj_send_event(menus05[i],LV_EVENT_VALUE_CHANGED,nullptr);render04();};
        auto every=powerLogs(0,{},-1);
        auto count=[&](auto test){return int(count_if(every.begin(),every.end(),test));};
        int problem=0,sum=0,outcomes[6]={};
        for(int i=1;i<6;i++){choose(1,i);sum+=outcomes[i]=totalAudit;if(offset04)problem=373;}
        if(sum!=int(every.size())||!outcomes[1]||!outcomes[2]||!outcomes[4]||!outcomes[5])problem=373;
        choose(1,4);
        if(!shownAudit.size()||any_of(shownAudit.begin(),shownAudit.end(),[](auto& r){return r[5].rfind("Skipped",0)&&r[5].rfind("Missed",0)&&r[5].rfind("Cancelled",0);}))problem=374;
        choose(1,0);
        auto id=targets.front().uuid;
        int at=int(find(ids05.begin(),ids05.end(),id)-ids05.begin());
        choose(3,at);
        if(auditDevice!=id||!eventDevice.empty()||totalAudit!=count([&](auto& r){return r[6]==id;}))problem=375;
        choose(3,0);
        if(folders04.empty())problem=375;
        else{
            choose(0,1);
            auto group=folders04[0].first;auto members=getGroups();
            if(auditGroup!=group||!eventGroup.empty()||!totalAudit||totalAudit!=count([&](auto& r){auto m=members.find(r[6]);
                return m!=members.end()&&(m->second.group==group||m->second.group.rfind(group+"/",0)==0);}))problem=375;
            capture06("audit-filter.bmp");
            choose(0,0);
        }
        // 搜尋原文與譯文，並可輸入中文。
        auditTerm="gracefulRESTART";render04();
        int raw=totalAudit;
        if(!raw||raw!=count([](auto& r){return r[4]=="GracefulRestart"||r[5].find("GracefulRestart")!=string::npos;}))problem=376;
        editing=&auditTerm;auditTerm.clear();
        SDL_Event typed{};typed.type=SDL_TEXTINPUT;SDL_strlcpy(typed.text.text,u8"重新",sizeof typed.text.text);powerKey(typed);
        if(auditTerm!=u8"重新")problem=377;
        editing=nullptr;auditTerm="no such record";render04();
        if(totalAudit||shownAudit.size()||listBar::events)problem=378;
        auditTerm.clear();choose(2,2);
        if(auditAge!=2||age05||totalAudit!=int(every.size()))problem=379;
        choose(2,0);
        if(problem){cout<<"audit filter "<<problem<<" sum "<<sum<<" of "<<every.size()<<" raw "<<raw<<endl;return problem;}
        if(totalAudit!=int(every.size())||!auditTerm.empty())return 380;
    }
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
        for(auto list:{host04,listBox06})for(uint32_t i=0;list&&i<lv_obj_get_child_count(list);i++){
            auto o=lv_obj_get_child(list,int(i));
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
        for(int page:{0,6,8}){navigate04(page);render04();if(!shows(powerPanel,tr("Ready"))||!shows(powerPanel,tr("On")))return 327;}
        {
            // 硬體清單顯示群組與標籤。
            auto was=groups;
            groups[d.node.uuid]={"Inventory/Shelf 7","blue,spare"};
            navigate04(8);render04();
            bool ok=shows(powerPanel,tr("GROUP / TAGS"))&&shows(powerPanel,"Inventory/Shelf 7")&&shows(powerPanel,"blue,spare")&&shows(powerPanel,tr("Ready"));
            capture06("inventory-groups.bmp");
            groups.erase(d.node.uuid);render04();
            ok=ok&&shows(powerPanel,"-")&&!shows(powerPanel,"Inventory/Shelf 7");
            // 主機電源欄隨狀態自動更新，未登入時不顯示。
            if(!shows(powerPanel,tr("HOST POWER"))||!shows(powerPanel,tr("On")))return 407;
            lastPower[d.node.uuid]="Off";
            for(int i=0;i<150&&!shows(powerPanel,tr("Off"));i++){tickPower();SDL_Delay(10);}
            if(!shows(powerPanel,tr("Off")))return 407;
            capture06("inventory-zh-TW-off.bmp");
            auto live=d.power;
            d.power=nullptr;render04();
            if(shows(powerPanel,tr("Off")))return 407;
            d.power=live;lastPower[d.node.uuid]="On";
            // 指示定位燈、遠端主控台、韌體與裝置設定頁也有群組與標籤欄。
            groups[d.node.uuid]={"Inventory/Shelf 7","blue,spare"};
            for(int page:{9,7,6,5}){
                if(page==5)target06={};
                navigate04(page);render04();
                if(!shows(powerPanel,tr("GROUP / TAGS"))||!shows(powerPanel,"Inventory/Shelf 7")||!shows(powerPanel,"blue,spare"))return 414;
            }
            // 各頁的篩選列，條件各自保留，結果不重複也不遺漏。
            auto planned=draft;draft={};
            for(int page:{7,6,9,0,1,5}){
                if(page==5)target06={};
                navigate04(page);render04();
                auto& f=listFilters05.at(page);
                const int all=int(devices.size());
                auto choose=[](int i,int n){lv_dropdown_set_selected(menus05[i],n);lv_obj_send_event(menus05[i],LV_EVENT_VALUE_CHANGED,nullptr);render04();};
                auto reset=[&]{
                    for(uint32_t i=0;i<lv_obj_get_child_count(host04);i++){
                        auto o=lv_obj_get_child(host04,int(i));
                        if(lv_obj_get_child_count(o)==1&&lv_obj_check_type(lv_obj_get_child(o,0),&lv_label_class)&&lv_label_get_text(lv_obj_get_child(o,0))==tr("Reset")){
                            lv_obj_send_event(o,LV_EVENT_CLICKED,nullptr);render04();return true;
                        }
                    }
                    return false;
                };
                if(listBar::total!=all)return 415;
                int ready=0,states=0,powers=0;
                for(int i=1;i<3;i++){choose(1,i);states+=listBar::total;if(i==1)ready=listBar::total;}
                choose(1,0);
                for(int i=1;i<4;i++){choose(2,i);powers+=listBar::total;}
                choose(2,0);
                if(states!=all||powers!=all||!ready)return 415;
                choose(3,int(find(ids05.begin(),ids05.end(),d.node.uuid)-ids05.begin()));
                if(listBar::total!=1||f.device!=d.node.uuid||!auditDevice.empty()||!eventDevice.empty())return 416;
                if(!reset()||!f.device.empty()||listBar::total!=all)return 416;
                int at=0;
                for(size_t i=0;i<folders04.size();i++)if(folders04[i].first=="Inventory")at=int(i)+1;
                if(!at)return 417;
                choose(0,at);
                if(listBar::total!=1||f.group!="Inventory"||!listFilters05.at(page==7?6:7).group.empty())return 417; // 含子群組
                capture06(page==7?"remote-zh-TW-filter.bmp":page==6?"firmware-zh-TW-filter.bmp":page==9?"locator-zh-TW-filter.bmp":page==5?"config-zh-TW-filter.bmp":page?"groups-zh-TW-filter.bmp":"power-zh-TW-filter.bmp");
                reset();
                editing=&f.term;
                SDL_Event typed{};typed.type=SDL_TEXTINPUT;SDL_strlcpy(typed.text.text,"SPARE",sizeof typed.text.text);powerKey(typed);render04();
                if(listBar::total!=1||!shows(powerPanel,"blue,spare"))return 418;
                editing=nullptr;f.term=u8"不存在";render04();
                if(listBar::total||!shows(powerPanel,tr("No matching devices. Reset the filters.")))return 418;
                if(!reset()||listBar::total!=all||!f.term.empty())return 418;
                if(page>1)continue;
                // 電源控制與群組已選取的裝置不會被篩選隱藏，取消選取後才依條件隱藏。
                draft.targets={{d.node.uuid,d.node.endpoint,d.user}};f.term=u8"不存在";render04();
                if(listBar::total!=1||!shows(powerPanel,"blue,spare"))return 419;
                capture06(page?"groups-zh-TW-kept.bmp":"power-zh-TW-kept.bmp");
                draft.targets.clear();render04();
                if(listBar::total)return 419;
                reset();
            }
            {
                // 排程依目標裝置、群組、動作與狀態篩選。
                auto kept=plans;plans.clear();
                const Target here{d.node.uuid,d.node.endpoint,d.user},gone{"gone-device","127.0.0.1:1","operator"};
                const char* does[]={"On","GracefulShutdown","On","PowerCycle"};
                for(int i=0;i<4;i++){
                    Schedule j;j.id=910000+i;j.action=does[i];j.due=time(nullptr)+3600*(i+1);j.enabled=i!=2;
                    j.targets={i%2?gone:here};if(i==3)j.targets.push_back(here);
                    plans[j.id]=j;
                }
                navigate04(2);render04();
                auto& f=listFilters05.at(2);
                auto shown=[]{return listBox06?listBar::total:0;}; // 沒有符合的排程時不建立清單
                auto choose=[&](int i,int n){lv_dropdown_set_selected(menus05[i],n);lv_obj_send_event(menus05[i],LV_EVENT_VALUE_CHANGED,nullptr);render04();return shown();};
                int sum=0;
                for(int i=1;i<=8;i++)sum+=choose(1,i);
                choose(1,0);
                if(sum!=4||shown()!=4)return 420;
                if(choose(2,1)!=3||choose(2,2)!=1||choose(2,0)!=4)return 420;
                if(choose(3,int(find(ids05.begin(),ids05.end(),d.node.uuid)-ids05.begin()))!=3||f.device!=d.node.uuid)return 421;
                choose(3,0);
                int at=0;
                for(size_t i=0;i<folders04.size();i++)if(folders04[i].first=="Inventory")at=int(i)+1;
                if(!at||choose(0,at)!=3)return 421;
                capture06("schedules-zh-TW-filter.bmp");
                choose(0,0);
                f.term="powercycle";render04();if(shown()!=1)return 422;
                f.term="blue";render04();if(shown()!=3)return 422;
                f.term=u8"不存在";render04();
                if(shown()||!shows(powerPanel,tr("No matching schedules. Reset the filters.")))return 422;
                f={};plans=kept;
            }
            draft=planned;
            groups=was;navigate04(7);render04();
            if(!ok)return 392;
            // 遠端主控台、韌體與裝置設定使用相同的主機電源欄。
            for(int page:{7,6,5}){
                navigate04(page);
                if(page==5)target06={};
                render04();
                if(!shows(powerPanel,tr("HOST POWER"))||!shows(powerPanel,tr("On")))return 408;
                lastPower[d.node.uuid]="Off";
                for(int i=0;i<150&&!shows(powerPanel,tr("Off"));i++){tickPower();SDL_Delay(10);}
                if(!shows(powerPanel,tr("Off")))return 408;
                capture06(page==7?"remote-zh-TW-off.bmp":page==6?"firmware-zh-TW-off.bmp":"config-zh-TW-off.bmp");
                d.power=nullptr;render04();
                if(shows(powerPanel,tr("Off")))return 408;
                d.power=live;lastPower[d.node.uuid]="On";
            }
        }
        navigate04(0);render04();capture06("config-power-ready.bmp");
        // 主機電源欄隨狀態更新，不必重新開啟頁面。未登入時不顯示先前的狀態。
        if(!shows(powerPanel,tr("HOST POWER"))||shows(powerPanel,tr("Off")))return 382;
        lastPower[d.node.uuid]="Off";
        for(int i=0;i<150&&!shows(powerPanel,tr("Off"));i++){tickPower();SDL_Delay(10);}
        if(!shows(powerPanel,tr("Off")))return 383;
        lastPower[d.node.uuid].clear();render04();
        if(shows(powerPanel,tr("Off"))||!shows(powerPanel,tr("Unknown")))return 384;
        lastPower[d.node.uuid]="Off";
        d.power=nullptr;
        render04();if(shows(powerPanel,tr("Off")))return 385;
        {
            // 群組頁使用相同的欄位。
            navigate04(1);render04();
            if(!shows(powerPanel,tr("HOST POWER"))||shows(powerPanel,tr("Off")))return 405;
            d.power=[](auto&&...){return PowerResult{};};render04();
            if(!shows(powerPanel,tr("Off")))return 405;
            // 開啟與關閉以顏色區分。
            function<bool(lv_obj_t*,const string&,int)> tinted=[&](lv_obj_t* o,const string& text,int tint){
                if(lv_obj_check_type(o,&lv_label_class)&&lv_label_get_text(o)==text&&
                    lv_color_to_u32(lv_obj_get_style_text_color(o,LV_PART_MAIN))==lv_color_to_u32(lv_color_hex(prefs::color(tint))))return true;
                for(uint32_t i=0;i<lv_obj_get_child_count(o);i++)if(tinted(lv_obj_get_child(o,i),text,tint))return true;
                return false;
            };
            if(!tinted(powerPanel,tr("Off"),0xffc467))return 406;
            capture06("groups-zh-TW-off.bmp");
            lastPower[d.node.uuid]="On";render04();
            if(!tinted(powerPanel,tr("On"),teal))return 406;
            lastPower[d.node.uuid]="Off";
            d.power=nullptr;navigate04(0);render04();
        }
        lastPower[d.node.uuid]="On";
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
        if(folders04!=want||!groupBar::events||lv_obj_get_child_count(groupBox)!=4)return 204;
        groupBar::move(99);
        if(groupTop!=3||lv_obj_get_child_count(groupBox)!=4)return 205;
        lv_obj_send_event(lv_obj_get_child(groupBox,3),LV_EVENT_CLICKED,nullptr);
        if(groupPath!="Lab/Rack2"||!powerDirty)return 205;
        render04();capture06("groups-list.bmp");
        if(groupTop!=3)return 205;
        groups.clear();render04();
        if(!folders04.empty()||groupBar::events||groupTop||lv_obj_get_child_count(groupBox))return 206;
        capture06("groups-empty.bmp");
        // 從畫面新增群組：路徑空白時不寫入，填入後建立，也可將裝置移出。
        groups=getGroups();auto before=groups;auto oldTags=tags04;
        auto tap=[](const string& text){
            for(auto list:{host04,listBox06})for(uint32_t i=0;list&&i<lv_obj_get_child_count(list);i++){
                auto o=lv_obj_get_child(list,int(i));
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
    {
        // 裝置、審核與排程清單以捲軸瀏覽，按鈕對應看得到的列。群組頁的兩份清單各自捲動。
        auto targetsKept=draft.targets;auto plansKept=plans;auto groupsKept=groups;auto pathKept=groupPath;
        const bool support=support07.open;
        vector<string> added;
        for(int i=0;i<14;i++){
            auto d=devices.at(targets.back().uuid);
            d.node.uuid="zz-bar-"+to_string(10+i);d.node.endpoint="203.0.113."+to_string(10+i);d.power={};
            groups[d.node.uuid]={"Bar/"+to_string(10+i),""};
            devices[d.node.uuid]=d;added.push_back(d.node.uuid);
        }
        const int count=int(devices.size());
        int problem=0;
        auto pager=[]{return string(lv_label_get_text(listPager06));};
        auto range=[](int first,int last,int all){return to_string(first)+" - "+to_string(last)+"   /   "+to_string(all);};
        for(int page:{5,3,6,7,15,16}){
            press(page);
            if(page==6){leave07();support07.open=true;}
            offset04=0;draft.targets.clear();render04();
            if(!listBar::events||listBar::total!=count||pager()!=range(1,9,count)||offset04)problem=358;
            listBar::move(99);
            if(offset04!=count-9||pager()!=range(count-8,count,count))problem=358;
            render04();
            if(offset04!=count-9)problem=358; // 重畫後留在原位置
            if(page==5||page==3){
                // 最後一列的 + 選取最後一台裝置。
                for(int i=int(lv_obj_get_child_count(listBox06))-1;i>=0;i--){
                    auto o=lv_obj_get_child(listBox06,i);
                    if(lv_obj_get_child_count(o)==1&&string(lv_label_get_text(lv_obj_get_child(o,0)))=="+"){lv_obj_send_event(o,LV_EVENT_CLICKED,nullptr);break;}
                }
                render04();
                if(draft.targets.size()!=1||draft.targets[0].uuid!=managed04().back().uuid||offset04!=count-9)problem=359;
            }
            if(page==3){
                groupTop=0;render04();
                if(!groupBar::events||groupBar::track==listBar::track)problem=360;
                groupBar::move(3);
                if(groupTop!=3||offset04!=count-9||listBar::top!=count-9)problem=360;
                listBar::move(1);
                if(offset04!=1||groupTop!=3||groupBar::top!=3)problem=360;
                capture06("groups-scroll.bmp");
            }
            if(page==5)capture06("power-scroll.bmp");
            if(page==6)capture06("firmware-scroll.bmp");
            if(page==7)capture06("remote-scroll.bmp");
            if(problem)break;
        }
        if(!problem){
            press(5);draft.targets=managed04();reviewing=true;offset04=0;render04();
            if(!listBar::events||listBar::total!=count)problem=361;
            listBar::move(99);
            if(pager()!=range(count-8,count,count))problem=361;
            capture06("power-review-scroll.bmp");reviewing=false;
            for(int i=0;i<12;i++){Schedule j;j.id=900000+i;j.action="On";j.due=time(nullptr)+3600*(i+1);j.targets={targets.back()};j.enabled=true;plans[j.id]=j;}
            press(14);
            if(!listBar::events||listBar::total!=int(plans.size()))problem=362;
            listBar::move(99);
            if(offset04!=int(plans.size())-9)problem=362;
            capture06("schedules-scroll.bmp");
        }
        for(auto& id:added)devices.erase(id);
        plans=plansKept;groups=groupsKept;groupPath=pathKept;groupTop=0;draft.targets=targetsKept;support07.open=support;
        press(5);
        if(problem)return problem;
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
{
    // 以滑鼠與鍵盤事件走完整個流程：選裝置、選動作、檢閱目標、輸入 YES、確認並執行。
    static lv_point_t mouse;static bool down;
    auto pointer=lv_indev_create();
    lv_indev_set_type(pointer,LV_INDEV_TYPE_POINTER);lv_indev_set_display(pointer,disp);
    lv_indev_set_read_cb(pointer,[](lv_indev_t*,lv_indev_data_t* d){d->point=mouse;d->state=down?LV_INDEV_STATE_PRESSED:LV_INDEV_STATE_RELEASED;});
    // 按下到放開之間畫面照常更新，和實際操作相同。
    auto cycle=[&]{for(int i=0;i<4;i++){lv_indev_read(pointer);lv_timer_handler();pollStreams();tickPower();arrange11();SDL_Delay(15);}};
    auto tap=[&](const string& text){
        lv_obj_update_layout(powerPanel);
        for(auto list:{host04,listBox06})for(uint32_t i=0;list&&i<lv_obj_get_child_count(list);i++){
            auto o=lv_obj_get_child(list,int(i));
            if(!lv_obj_get_child_count(o)||!lv_obj_check_type(lv_obj_get_child(o,0),&lv_label_class)||text!=lv_label_get_text(lv_obj_get_child(o,0)))continue;
            lv_area_t a;lv_obj_get_coords(o,&a);
            mouse={(a.x1+a.x2)/2,(a.y1+a.y2)/2};
            down=true;lv_indev_read(pointer);powerDirty=true;cycle();down=false;cycle();
            return true;
        }
        return false;
    };
    auto type=[](const char* text){SDL_Event e{};e.type=SDL_TEXTINPUT;SDL_strlcpy(e.text.text,text,sizeof e.text.text);powerKey(e);};
    auto kept=draft;draft={};navigate04(0);render04();lv_timer_handler();
    int problem=0,reads=0;
    // 不送到模擬器。BMC 接受後隔幾次讀取才真的關機。
    auto real=devices;followStep=1;
    for(auto& [id,d]:devices){
        d.power=[](const string&){return PowerResult{"Accepted: not verified","On"};};
        d.powerState=[&]()->PowerResult{if(++reads==1)throw runtime_error("busy");return {"",reads<4?"On":"Off"};};
    }
    // 選取裝置前不能選動作。選取後讀取支援的動作，只啟用 BMC 有公告的。
    optionStep=1;int asked=0;PowerOptions offer{{"On","ForceOff","GracefulShutdown","GracefulRestart","ForceRestart","PowerCycle","BMC Reset"},true,true,false,"Host: On, ForceOff; BMC: GracefulRestart"};
    options04.clear();
    for(auto& [id,d]:devices)d.powerOptions=[&]{asked++;SDL_Delay(20);return offer;};
    auto settle=[&]{for(int i=0;i<100&&any_of(draft.targets.begin(),draft.targets.end(),[](auto& t){return !options04[t.uuid].ready||options04[t.uuid].stale||options04[t.uuid].task.valid();});i++)cycle();cycle();};
    if(offered04("BMC Reset")||!tap(tr("ForceOff"))||!draft.action.empty()||asked||offerNote04()!="Select devices with + on the left first.")problem=398;
    else if(!tap("+")||draft.targets.size()!=1)problem=366;
    else if(settle(),asked!=1||offerNote04()!="Unsupported actions are disabled.")problem=398;
    else if(!tap(tr("Nmi"))||!draft.action.empty())problem=398;
    else if(AuditFilter own{draft.targets[0].uuid};powerLogs(0,own,1)[0][4]!="Power / Read"||powerLogs(0,own,1)[0][5].find("Host: On, ForceOff; BMC: GracefulRestart / ")!=0)problem=398;
    else if(!tap(tr("ForceOff"))||draft.action!="ForceOff")problem=367;
    else if(!tap(tr("Review targets"))||!reviewing)problem=368;
    else{
        for(auto c:{"Y","E","S"})type(c);
        cycle();
        if(confirm04!="YES"||!tap(tr("Confirm and run"))||reviewing||section!=3)problem=369;
        else{
            for(int i=0;i<200&&(runs.size()||follows.size());i++)cycle();
            auto id=draft.targets.empty()?managed04().front().uuid:draft.targets.front().uuid;
            if(reads!=4||lastOutcome[id]!="Verified: On > Off"||lastPower[id]!="Off"||
               powerMessage.find("Verified: On > Off")==string::npos)problem=370;
            else{
                // 期限內沒有改變時保留尚未確認。
                followLimit=30;reads=-100000;
                Schedule again{jobId(),"GracefulShutdown",{{id,devices.at(id).node.endpoint,devices.at(id).user}}};
                enqueue(again);
                for(int i=0;i<200&&(runs.size()||follows.size());i++)cycle();
                if(follows.size()||lastOutcome[id]!="Accepted: not verified"||powerMessage.find("Accepted: not verified")==string::npos)problem=371;
                lastPower[id]="On";
            }
            if(!problem){
                // 重新啟動以 LastResetTime 改變，或關機後又開機為準。
                restartLimit=3000;
                auto& d=devices.at(id);
                auto run=[&](const char* action,vector<PowerResult> states){
                    size_t at=0;
                    d.power=[](const string&){return PowerResult{"Accepted: not verified","On","t1"};};
                    d.powerState=[&]{auto s=states[min(at,states.size()-1)];at++;return s;};
                    enqueue({jobId(),action,{{id,d.node.endpoint,d.user}}});
                    for(int i=0;i<200&&(runs.size()||follows.size());i++)cycle();
                    return lastOutcome[id];
                };
                if(run("PowerCycle",{{"","On"},{"","Off"},{"","On"}})!="Verified: reset"||lastPower[id]!="On")problem=388;
                if(run("GracefulRestart",{{"","On","t1"},{"","On","t2"}})!="Verified: reset")problem=388;
                // BMC 日誌先有重置、後有開機自檢的紀錄才算數。順序不對、只有開機或先前的紀錄都不採用。
                int serial=0;
                auto note=[&](const char* created,const char* origin,const char* message){
                    accept05(id,EventBatch{{{"restart-"+to_string(++serial),string("Event.1.0.")+origin,"OK",message,"Log",created}},false,true});
                };
                const char *power="SystemPowerAction",*file="FileUploaded",*smbios="The fullsmbios file was uploaded successfully.";
                note("2098-01-01T00:00:00Z",power,"The system power reset was initiated");note("2098-01-01T00:00:50Z",file,smbios);
                auto base=newestLog(id);
                if(base!="2098-01-01T00:00:50Z"||restartLogged(id,base)||restartLogged(id,"")||!restartLogged(id,"2097-01-01T00:00:00Z"))problem=390;
                note("2098-01-01T00:01:00Z",file,smbios);note("2098-01-01T00:02:00Z",power,"The system power on was initiated");note("2098-01-01T00:02:50Z",file,smbios);
                if(restartLogged(id,base))problem=390;
                note("2098-01-01T00:03:00Z",power,"The system software shutdown was initiated");
                if(restartLogged(id,base))problem=390;
                note("2098-01-01T00:03:50Z",file,smbios);
                if(!restartLogged(id,base))problem=390;
                for(const char* action:{"GracefulRestart","ForceRestart"}){
                    int reads=0;string day=string(action)=="ForceRestart"?"2098-01-03T":"2098-01-02T";
                    d.power=[](const string&){return PowerResult{"Accepted: not verified","On"};};
                    d.powerState=[&]{reads++;return PowerResult{"","On"};};
                    enqueue({jobId(),action,{{id,d.node.endpoint,d.user}}});
                    for(int i=0;i<200&&reads<2;i++)cycle();
                    if(follows.size()!=1||lastOutcome[id]!="Accepted: not verified")problem=391;
                    note((day+"00:00:00Z").c_str(),power,"The system power reset was initiated");note((day+"00:00:45Z").c_str(),file,smbios);
                    for(int i=0;i<200&&follows.size();i++)cycle();
                    if(lastOutcome[id]!="Verified: reset")problem=391;
                }
                restartLimit=30;
                if(run("ForceRestart",{{"","On","t1"}})!="Accepted: not verified")problem=388;
                // 主機狀態與動作不符時，檢閱頁先提醒。排程不提醒，執行時的狀態可能不同。
                auto was=draft;auto page=section;int mode=mode04;
                draft={};draft.targets={{id,d.node.endpoint,d.user}};navigate04(0);mode04=0;
                auto told=[&](const char* action,const char* state){draft.action=action;lastPower[id]=state;return mismatch04(draft.targets[0]);};
                if(told("PowerCycle","Off").find("Choose On")==string::npos||told("On","On").empty()||!told("On","Off").empty()||
                   !told("PowerCycle","On").empty()||!told("BMC Reset","Off").empty())problem=389;
                told("PowerCycle","Off");review04();render04();capture06("power-review-off.bmp");
                mode04=2;if(!mismatch04(draft.targets[0]).empty())problem=389;
                if(tone04("x   /   PowerCycle   /   Skipped: already off")==teal||tone04("x   /   On   /   Verified: Off > On")!=teal)problem=389;
                draft=was;mode04=mode;navigate04(page);lastPower[id]="On";
            }
            if(!problem){
                // 開關機時短暫逾時不結束登入，恢復後重新計算，連續三輪才停止。
                auto& d=devices.at(id);auto& st=streams[id];
                auto good=st.latest;int kept=st.count,rounds=0;
                d.halt=make_shared<atomic_bool>(false);d.sample={};
                for(int i=0;i<200&&st.job.valid();i++)cycle();
                st.count=st.skipped=0;st.error.clear();
                {
                    // 主機電源改變時各記一筆稽核。第一次讀取、讀不到與沒有改變時不記。
                    auto kept=knownPower[id];
                    AuditFilter own{id};
                    auto noted=[&]{int n=0;for(auto& r:powerLogs(0,own,200))n+=r[4]=="Host power";return n;};
                    auto first=noted();
                    auto read=[&](const char* state){
                        auto seen=good;seen.power=state;st.due=0;
                        d.sample=[seen]{return seen;};
                        for(int i=0,now=st.count;i<200&&st.count==now;i++)cycle();
                        d.sample={};
                        for(int i=0;i<200&&st.job.valid();i++)cycle();
                        return noted()-first;
                    };
                    knownPower.erase(id);
                    if(read("On")||read("On")||read("")||read("Off")!=1||read("")!=1||read("Off")!=1||read("On")!=2)problem=397;
                    auto row=powerLogs(0,own,1)[0];
                    if(row[2]!=d.node.endpoint||row[3]!=d.user||row[4]!="Host power"||row[5].find("Off > On")!=0||action04(row[4])!=tr("Host power"))problem=397;
                    // 由本程式送出的指令也記一筆，之後讀到相同狀態不重複。
                    d.power=[](const string&){return PowerResult{"Verified: On > Off","Off"};};
                    enqueue({jobId(),"ForceOff",{{id,d.node.endpoint,d.user}}});
                    for(int i=0;i<200&&runs.size();i++)cycle();
                    if(noted()-first!=3||read("Off")!=3||read("On")!=4)problem=397;
                    knownPower[id]=kept;st.count=st.skipped=0;st.error.clear();
                }
                // 剛送出過關機指令，寬限期內逾時只記錄，不登出也不計次。
                if(!changing04(id)||graceUntil[id]-queueMs()<=60000||graceUntil[id]-queueMs()>120000)problem=386;
                AuditFilter mine{id};
                auto logged=powerLogCount(mine);
                d.power=[](const string&){return PowerResult{};};
                d.sample=[&]()->Samples{rounds++;throw Unreachable11("Endpoint unreachable or timed out","timeout at /redfish/v1/Chassis");};
                for(int i=0;i<200&&rounds<5;i++)cycle();
                bool live=bool(d.sample);d.sample={}; // 停止下一輪，等這一輪的結果記錄完
                for(int i=0;i<200&&st.job.valid();i++)cycle();
                if(rounds<5||!live||!d.power||st.offline||st.skipped||!st.error.empty()||powerLogCount(mine)!=logged+rounds||
                   powerLogs(0,mine,1)[0][5].find("Skipped: timeout at /redfish/v1/Chassis; host power changing; after ")!=0)problem=386;
                // 寬限只適用逾時。寬限期內的 401、403 與其他 HTTP 錯誤都依平常的規則處理。
                auto refuse=[&](const char* detail,bool retry,bool renewed){
                    rounds=0;logged=powerLogCount(mine);st.due=0;
                    d.power=[](const string&){return PowerResult{};};
                    d.sample=[=,&rounds]()->Samples{rounds++;throw SampleError("Authentication denied. No retry.",detail,retry,renewed);};
                    for(int i=0;i<200&&rounds<5&&d.sample;i++)cycle();
                    bool on=bool(d.sample);d.sample={};
                    for(int i=0;i<200&&st.job.valid();i++)cycle();
                    bool kept=on&&d.power&&rounds>=5&&st.error.empty()&&!st.skipped&&powerLogCount(mine)==logged+rounds;
                    st.error.clear();st.skipped=0;
                    return kept;
                };
                for(const char* detail:{"HTTP 401 at /test; session check HTTP 401","HTTP 403 at /test; session check HTTP 403 after 31 s"}){
                    if(refuse(detail,false,false)||rounds!=1||!changing04(id))problem=395;
                    if(powerLogs(0,mine,1)[0][5].find("Stopped: "+string(detail)+"; after ")!=0)problem=395;
                }
                if(refuse("HTTP 503 at /test",false,false)||rounds!=1||powerLogs(0,mine,1)[0][5].find("Stopped: HTTP 503")!=0)problem=395;
                if(refuse("HTTP 403 at /test; session still valid",true,false)||rounds!=3)problem=395;
                // 已自動重新登入時略過這一輪並記錄，不計入連續次數。
                st.skipped=2;
                if(!refuse("HTTP 401 at /test; session check HTTP 401; signed in again",false,true))problem=396;
                if(powerLogs(0,mine,1)[0][5].find("Skipped: HTTP 401 at /test; session check HTTP 401; signed in again; after ")!=0)problem=396;
                // 指令被略過時不給寬限，期滿後恢復連續三輪的規則。
                graceUntil.clear();
                d.power=[](const string&){return PowerResult{"Skipped: already on","On"};};
                enqueue({jobId(),"On",{{id,d.node.endpoint,d.user}}});
                for(int i=0;i<200&&runs.size();i++)cycle();
                if(changing04(id))problem=387;
                graceUntil[id]=queueMs()-1;if(changing04(id)||st.skipped)problem=387;
                rounds=0;st.due=0;
                d.sample=[&]()->Samples{
                    if(++rounds==3)return good;
                    throw Unreachable11("Endpoint unreachable or timed out","timeout at /redfish/v1/Chassis/Board/Sensors/Fan");
                };
                for(int i=0;i<200&&d.sample;i++)cycle();
                if(!problem&&(rounds!=6||d.sample||d.power||!st.offline))problem=372;
                st=Stream{};st.latest=good;st.count=kept;
                observe112(id,nowMs(),true);
                cout<<"timeouts rounds "<<rounds<<endl;
            }
        }
    }
    if(!problem){
        // 多台時只能選共有的動作。讀不到時保留可選。
        auto was=draft;auto before=section;draft={};options04.clear();navigate04(0);
        auto all=managed04();
        if(all.size()<2)problem=399;
        else{
            auto &a=devices.at(all[0].uuid),&b=devices.at(all[1].uuid);
            a.powerOptions=[]{return PowerOptions{{"On","BMC Reset"},true,true};};
            b.powerOptions=[]{return PowerOptions{{"On","ForceOff"},true,true};};
            a.power=b.power=[](const string&){return PowerResult{};};
            auto nodes=report.nodes;report.nodes={a.node,b.node};
            draft.targets={all[0]};settle();
            if(!offered04("On")||!offered04("BMC Reset")||offered04("ForceOff"))problem=399;
            draft.targets.push_back(all[1]);settle();
            if(!offered04("On")||offered04("BMC Reset")||offered04("ForceOff")||offered04("Nmi")||
               offerNote04()!="Only actions shared by all are enabled.")problem=399;
            capture06("power-options.bmp");
            draft.action="ForceOff";lastPower[all[0].uuid]=lastPower[all[1].uuid]="On";
            if(mismatch04(all[0]).find("This device does not support")!=0||!mismatch04(all[1]).empty())problem=399;
            try{review04();problem=399;}catch(const runtime_error& e){if(string(e.what())!="Not every selected device supports this action.")problem=399;}
            // 電源狀態改變或重新選取時再讀一次，讀取期間沿用先前的結果。
            b.powerOptions=[]()->PowerOptions{throw runtime_error("busy");};
            draft.targets={all[1]};knownPower[all[1].uuid]="On";notePower(all[1].uuid,"Off");
            if(offered04("Nmi"))problem=399;
            settle();
            // 讀取失敗時保留先前的清單。
            if(!offered04("On")||!offered04("ForceOff")||offered04("GracefulRestart")||offered04("BMC Reset")||options04[all[1].uuid].tries!=optionTries)problem=399;
            // 只讀到一部分時更新該部分，其餘保留。
            b.powerOptions=[]{return PowerOptions{{"BMC Reset"},false,true,true};};
            refreshOptions04(all[1].uuid);settle();
            if(!offered04("ForceOff")||!offered04("BMC Reset")||offered04("Nmi")||!options04[all[1].uuid].found.forced)problem=399;
            // 登出後沿用先前的清單。
            {auto call=b.power;b.power={};if(!offered04("ForceOff")||offered04("Nmi"))problem=399;b.power=call;}
            // 從未讀到時不能選，之後讀到就啟用。
            int calls=0;options04.clear();
            b.powerOptions=[&]{return ++calls<3?PowerOptions{}:PowerOptions{{"On","ForceOff"},true,true};};
            settle();
            if(calls!=3||!offered04("ForceOff")||offered04("GracefulRestart"))problem=399;
            options04.clear();b.powerOptions=[]{return PowerOptions{};};settle();
            if(any_of(actions.begin(),actions.end(),offered04)||offerNote04()!="Not read. Clear and select again to retry.")problem=399;
            {auto call=b.power;b.power={};if(offerNote04()!="Sign in to read the supported actions.")problem=399;b.power=call;}
            report.nodes=nodes;
        }
        reviewing=false;options04.clear();draft=was;navigate04(before);
    }
    followStep=3000;followLimit=180000;restartLimit=300000;
    if(!problem){
        // 只清除符合篩選條件的紀錄。先備份，清除紀錄本身不會被清除，視窗開啟後才寫入的也保留。
        auto was=draft;auto before=section;
        const Target spot{"","-","-"};
        auto countAll=[]{return powerLogCount();};
        auditDevice.clear();auditGroup.clear();auditKind=auditAge=0;
        logPower(0,spot,"Wipe audit","One");logPower(0,spot,"Wipe audit","Two");
        navigate04(3);auditTerm="Wipe audit";render04();
        const int start=countAll();
        openClear04();render04();
        if(!clearOpen05()||clearing04.size()!=2||countAll()!=start)problem=400;
        capture06("audit-clear.bmp");
        SDL_Event esc{};esc.type=SDL_KEYDOWN;esc.key.keysym.sym=SDLK_ESCAPE;powerKey(esc);
        if(clearOpen05()||countAll()!=start)problem=400;
        openClear04();logPower(0,spot,"Wipe audit","Late");render04();handlers.back()();
        auto entry=powerLogs(0,{},1)[0];
        if(clearOpen05()||countAll()!=start||entry[4]!=clearedAudit||entry[5].find("2 records / All outcomes / All time / Wipe audit / Backup created: ")!=0||
           powerMessage.find("2 audit records cleared.")!=0)problem=400;
        auto name=entry[5].substr(entry[5].find("created: ")+9);name.resize(name.find(" / "));
        if(!filesystem::is_regular_file(filesystem::u8path(exportDir+name)))problem=400;
        // 清除紀錄不能再清除。沒有符合的紀錄時不開啟視窗。
        auditTerm=clearedAudit;render04();openClear04();
        if(clearOpen05()||powerMessage!="No matching records to clear."||clearPowerLogs({entry[7]},"Test")!=0)problem=401;
        // 備份失敗時不刪除。
        auditTerm="Late";render04();openClear04();
        {auto dir=exportDir;exportDir+="missing/";try{clearNow04(clearing04,"Test");problem=401;}catch(const exception&){}exportDir=dir;}
        if(clearing04.size()!=1||powerLogs(0,auditFilter,-1).empty()||foundAudit.size()!=1)problem=401;
        closeClear05();auditTerm.clear();draft=was;navigate04(before);
    }
    optionStep=3000;options04.clear();stopQueue();devices=real;lv_indev_delete(pointer);
    cout<<"mouse flow "<<problem<<" targets "<<draft.targets.size()<<" action "<<draft.action<<" message "<<powerMessage<<endl;
    if(problem)return problem;
    draft=kept;navigate04(0);
}
cout<<"power checks passed"<<endl;
break;
