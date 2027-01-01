auto id05=targets.front().uuid;
auto reader=devices.at(id05).events;
auto first05=reader(true,true);
if(!first05.stream||!first05.polled||accept05(id05,first05)!=1)return 55;
if(!deliverNotice(eventPayload("127.0.0.1:18441",first05.entries.front()),true))return 66;
// 正式傳送使用系統信任的憑證，不接受模擬器的測試憑證。
if(SDL_getenv("BMC_WEBHOOK")&&(!externalEnabled()||deliverNotice(eventPayload("127.0.0.1:18441",first05.entries.front()),false)))return 231;
auto second05=reader(true,false);
if(second05.stream||!second05.polled||accept05(id05,second05)!=1)return 56;
if(accept05(id05,reader(false,true))!=0)return 57;
if(eventRows("Fan","QA","Critical",0,10,0).size()!=2)return 58;
if(!eventRows("Fan","Rack9","All",0,10,0).empty())return 59;
auto all05=filtered05(10,0);
if(all05.size()!=3||all05[0][3]!="OK"||all05[1][7]!="0"||all05[2][4]!="SSE")return 60;
acknowledge(all05[2][0]);export05(false);export05(true);
feeds[id05].state="Polling";
navigate04(4);render04();lv_refr_now(disp);
if(SDL_getenv("BMC_CAPTURE")){
    auto r=SDL_GetRenderer(window);
    auto surface=SDL_CreateRGBSurfaceWithFormat(0,1280,800,32,SDL_PIXELFORMAT_ARGB8888);
    if(!r||!surface||SDL_RenderReadPixels(r,nullptr,SDL_PIXELFORMAT_ARGB8888,
        surface->pixels,surface->pitch)||SDL_SaveBMP(surface,"events.bmp"))return 61;
    SDL_FreeSurface(surface);
}
{
    // 舊版截斷的訊息在再次讀取時補回全文，不重複新增，也不改變其他紀錄。
    const string whole="T_LONG "+string(200,'x')+" end",stamp="2026-01-02T00:00:00Z";
    auto rows=[]{return eventRows("T_LONG","","All",0,10,0);};
    Notice cut{"T1|"+stamp,"T_CODE","Info",whole.substr(0,128),"Log",stamp},full=cut;full.message=whole;
    saveNotice(id05,cut,1);
    if(rows().size()!=1||rows()[0][5].size()!=128||saveNotice(id05,full,2)||rows().size()!=1||rows()[0][5]!=whole)return 294;
    // 重新編號的舊日誌同樣補回，開頭相同的另一筆仍視為不同事件。
    cut.key="T2|2026-01-03T00:00:00Z";cut.created="2026-01-03T00:00:00Z";saveNotice(id05,cut,3);
    full.key="T9|"+cut.created;full.created=cut.created;saveNotice(id05,full,4);
    if(rows().size()!=2||rows()[0][5]!=whole)return 295;
    auto other=full;other.key="T10|"+cut.created;other.message=whole+" 2";saveNotice(id05,other,5);
    if(rows().size()!=3)return 296;
    clearEvents("T_LONG","","All",0,newestEvent());
}
{
    // 風扇從有讀值變成 Absent 時警告，恢復時記錄 OK。空插槽、關機、其他感測器與單獨的恢復不記錄。
    auto fan=[](const char* name,const char* unit,const char* fixed){Sensor s{string("/t/")+name,name,unit,fixed[0]?NAN:900.0};s.fixed=fixed;return s;};
    auto step=[&](Sensor a,Sensor b,const char* power="On"){
        static long long ms=1;
        Samples x{a},y{b};y.power=power;
        int n=eventCount("T_","","All",0);sensorEvents05(id05,x,y,ms++);
        return eventCount("T_","","All",0)-n;
    };
    auto ok=fan("T_FAN4","RPM",""),gone=fan("T_FAN4","RPM","Absent");
    if(step(gone,ok)||step(gone,gone)||step(ok,gone,"Off")||step(gone,ok))return 187;
    if(step(fan("T_TEMP","C",""),fan("T_TEMP","C","Absent"))||step(fan("T_SLOT","RPM","Disabled"),fan("T_SLOT","RPM","Absent")))return 187;
    if(step(ok,gone)!=1||step(gone,gone)||step(gone,ok)!=1)return 188;
    auto rows=eventRows("T_FAN4","","All",0,10,0);
    if(rows.size()!=2||rows[0][3]!="OK"||rows[0][7]!="1"||rows[1][3]!="Warning"||rows[1][5]!="T_FAN4   Absent"||rows[1][7]!="1")return 188;
    // 重新登入後與上次保存的狀態比較。
    Samples kept{fan("T_FAN5","RPM",""),fan("T_FAN6","RPM","Absent"),fan("T_TEMP","C","")};
    kept[0].low=true;kept[0].warn=1000;kept[0].critical=100;
    record("fan-test",kept,1000);
    auto before=savedFans("fan-test");
    if(before.size()!=2||before[0].state()!="OK"||before[1].state()!="Absent")return 190;
    if(step(before[0],fan("T_FAN5","RPM","Absent"))!=1||step(before[1],fan("T_FAN6","RPM","")))return 190;
    if(step(fan("T_FAN5","RPM","Absent"),fan("T_FAN5","RPM",""))!=1)return 190;
    // BMC 重新編號後，相同的日誌不重複保存。內容、時間不同或時鐘未設定時仍保存。
    auto log=[&](const char* id,const char* text,const char* when){
        int n=eventCount("Renumber","","All",0);
        saveNotice(id05,{string(id)+"|"+when,"Renumber","Info",text,"Log",when},nowMs());
        return eventCount("Renumber","","All",0)-n;
    };
    if(log("452","Renumber A","2026-01-05T00:00:00Z")!=1||log("447","Renumber A","2026-01-05T00:00:00Z")||log("446","Renumber B","2026-01-05T00:00:00Z")!=1||
       log("445","Renumber A","2026-01-05T00:00:01Z")!=1||log("1","Renumber A","1970-01-01T00:00:05Z")!=1||log("2","Renumber A","1970-01-01T00:00:05Z")!=1)return 189;
}
Notice boundary{"a","test","Warning","=example","Sensor",""};
auto t05=nowMs();
Notice stale{"archive","archive","Critical","Historical entry","Log","2020-01-01T00:00:00Z"};
if(saveNotice(id05,stale,t05))return 67;
if(eventRows("Historical","","All",0,10,0).size()!=1)return 68;
if(!saveNotice(id05,boundary,t05))return 62;
boundary.key="b";if(saveNotice(id05,boundary,t05+299999))return 63;
boundary.key="c";if(!saveNotice(id05,boundary,t05+300000))return 64;
boundary.key="old";saveNotice(id05,boundary,t05-91LL*86400000);cleanEvents(t05);
if(quote05("=example",false)!="\"'=example\"")return 65;
{
    // 長訊息在清單中維持一行，點選後顯示全文，Esc 關閉。
    string longText="Long entry";
    while(longText.size()<400)longText+=" voltage regulator reading is outside the allowed range";
    for(int i=0;i<3;i++)saveNotice(id05,{"long"+to_string(i),"long"+to_string(i),i?"Warning":"Critical",
        i==2?"Long entry\nsecond line":longText,"Log","2026-01-01T00:00:0"+to_string(i)+"Z"},t05);
    auto shot=[&](const char* name){
        lv_refr_now(disp);
        if(!SDL_getenv("BMC_CAPTURE"))return true;
        auto surface=SDL_CreateRGBSurfaceWithFormat(0,1280,800,32,SDL_PIXELFORMAT_ARGB8888);
        bool ok=surface&&!SDL_RenderReadPixels(SDL_GetRenderer(window),nullptr,SDL_PIXELFORMAT_ARGB8888,surface->pixels,surface->pitch)&&!SDL_SaveBMP(surface,name);
        SDL_FreeSurface(surface);return ok;
    };
    eventTerm="Long entry";offset04=0;render04();lv_obj_update_layout(powerPanel);
    if(lv_obj_get_child_count(eventBox)!=3||listBar::events)return 120;
    for(int i=0;i<3;i++){
        auto message=lv_obj_get_child(lv_obj_get_child(eventBox,i),5);
        string text=lv_label_get_text(message);
        if(text.rfind("Long entry",0)!=0||text.find('\n')!=string::npos||lv_obj_get_height(message)>22||lv_obj_get_width(message)!=392)return 121;
    }
    if(!shot("events-long.bmp"))return 122;
    eventTerm=longText.substr(0,60);render04();
    lv_obj_send_event(lv_obj_get_child(eventBox,0),LV_EVENT_CLICKED,nullptr);
    if(openedEvent.size()!=12||openedEvent[5]!=longText||!powerDirty)return 123;
    render04();if(!shot("events-detail.bmp"))return 124;
    SDL_Event esc{};esc.type=SDL_KEYDOWN;esc.key.keysym.sym=SDLK_ESCAPE;powerKey(esc);
    if(!openedEvent.empty())return 125;
    // 捲軸：範圍、點選與確認都對應看得到的列，更新後留在原位置，主畫面不會搶走捲軸。
    for(int i=0;i<40;i++)saveNotice(id05,{"bar"+to_string(i),"bar"+to_string(i),"Warning","Bar "+to_string(i)+".","Log","2026-01-02T00:00:00Z"},t05);
    auto first=[](int i){return shownEvents.at(i).at(5);};
    auto range=[]{return string(lv_label_get_text(eventPager));};
    // 顯示並可搜尋自訂名稱，已移除的裝置以「-」表示。
    const string alias=u8"機房 A 第一機櫃 測試用的長名稱";
    renameDevice(id05,alias);devices.at(id05).alias=alias;
    eventTerm="Bar ";offset04=0;render04();
    if(string(lv_label_get_text(lv_obj_get_child(lv_obj_get_child(eventBox,0),1))).rfind(u8"機房 A",0)!=0||
       !eventCount(alias,"","All",0)||deviceName04("removed")!="-")return 185;
    if(!listBar::events||eventCount("Bar ","","All",0)!=40||range()!="1 - 9   /   40"||first(0)!="Bar 39.")return 126;
    listBar::move(5);
    if(offset04!=5||range()!="6 - 14   /   40"||first(0)!="Bar 34."||lv_obj_get_child_count(eventBox)!=9||!shot("events-scroll.bmp"))return 127;
    renameDevice(id05,"");devices.at(id05).alias.clear();
    if(eventCount(alias,"","All",0))return 185;
    lv_obj_send_event(lv_obj_get_child(eventBox,2),LV_EVENT_CLICKED,nullptr);
    if(openedEvent.empty()||openedEvent[5]!="Bar 32.")return 128;
    powerKey(esc);
    lv_obj_send_event(lv_obj_get_child(lv_obj_get_child(eventBox,1),6),LV_EVENT_CLICKED,nullptr);
    draw();render04();
    if(offset04!=5||first(1)!="Bar 33."||shownEvents[1][6]!="1"||shownEvents[0][6]!="0"||!dash11::update112||!listBar::events)return 129;
    listBar::move(999);
    if(offset04!=31||range()!="32 - 40   /   40"||first(8)!="Bar 0.")return 130;
    saveNotice(id05,{"bar40","bar40","Warning","Bar 40.","Log","2026-01-02T00:00:00Z"},t05);
    listBar::held=true;powerDirty=true;tickPower();if(total05!=40)return 131;
    listBar::held=false;tickPower();if(total05!=41||offset04!=31)return 132;
    eventTerm="Bar 3";powerDirty=true;render04();if(offset04!=2||range()!="3 - 11   /   11")return 133;
    navigate04(2);render04();if(listBar::events)return 134;
    navigate04(4);
    {
        // 只清除符合篩選且在開啟確認視窗前收到的事件。清除後重新讀到相同日誌不再出現，並記入稽核。
        auto put=[&](const char* id,const string& text){saveNotice(id05,{id,text,"Warning",text,"Log","2026-01-03T00:00:00Z"},t05);};
        auto countOf=[](const char* text){return eventCount(text,"","All",0);};
        put("w1","Wipe one");put("w2","Wipe two");put("w3","Keep one");
        int others=countOf("")-2;
        eventTerm="Wipe";render04();openClear05();render04();
        if(!clearOpen05()||clear05.count!=2||!shot("events-clear.bmp"))return 191;
        powerKey(esc);if(clearOpen05()||countOf("Wipe")!=2)return 191;
        openClear05();put("w4","Wipe late");render04();handlers.back()();
        if(clearOpen05()||countOf("Wipe")!=1||countOf("")!=others+1||countOf("Keep one")!=1)return 192;
        put("w1","Wipe one");put("renumbered","Wipe two");
        if(countOf("Wipe")!=1||!powerDirty)return 192;
        auto entry=powerLogs(0)[0];
        if(entry[4]!="Clear events"||entry[5].rfind("2 events / All / All time / Wipe / ",0)!=0||deviceName04(entry[6])!="-")return 193;
        eventTerm="Nothing here";openClear05();if(clearOpen05())return 193;
        eventTerm.clear();render04();if(!shot("events-top.bmp"))return 193;
    }
    {
        // 群組、嚴重度與時間以下拉選單篩選。選單展開時不重繪，Esc 或選取後關閉。
        auto old=groups[id05];
        groups[id05]={"Lab/Events","web"};assignGroup(id05,groups[id05]);
        auto choose=[](int i,int n){lv_dropdown_set_selected(menus05[i],n);lv_obj_send_event(menus05[i],LV_EVENT_VALUE_CHANGED,nullptr);render04();};
        render04();
        auto options=string(lv_dropdown_get_options(menus05[0]));
        if(options.rfind(tr("All groups")+"\n",0)!=0||options.find("\nLab/Events")==string::npos)return 211;
        int pick=1;while(folders04.at(pick-1).first!="Lab/Events")pick++;
        choose(0,pick);
        if(eventGroup!="Lab/Events"||int(lv_dropdown_get_selected(menus05[0]))!=pick||!total05||total05!=eventCount("","Lab/Events","All",0))return 211;
        choose(1,1);
        if(level05!=1||!total05||total05!=eventCount("","Lab/Events","Critical",0)||any_of(shownEvents.begin(),shownEvents.end(),[](auto& r){return r[3]!="Critical";}))return 212;
        choose(1,0);choose(2,2);if(level05||age05!=2)return 212;
        choose(2,0);
        // 裝置選單只查選取的裝置，匯出與清除套用相同條件。長名稱截短，不蓋住箭頭。
        eventGroup.clear();render04();
        if(ids05.size()!=devices.size()+1||int(lv_dropdown_get_option_count(menus05[3]))!=int(ids05.size())||lv_dropdown_get_selected(menus05[3]))return 215;
        const int everything=total05;
        string other;for(auto& [id,d]:devices)if(id!=id05)other=id;
        const string target=other.empty()?"another-device":other;
        saveNotice(target,{"dev1","dev1","Warning","Other device","Log","2026-01-04T00:00:00Z"},t05);
        render04();if(total05!=everything+(other.empty()?0:1)&&total05!=everything+1)return 215;
        renameDevice(id05,string(60,'W'));devices.at(id05).alias=string(60,'W');render04();
        choose(3,int(find(ids05.begin(),ids05.end(),id05)-ids05.begin()));
        if(eventDevice!=id05||total05!=eventCount("","","All",0,id05)||total05!=everything||any_of(shownEvents.begin(),shownEvents.end(),[](auto& r){return r[10]!=eventDevice;}))return 216;
        lv_point_t wide;lv_text_get_size(&wide,lv_dropdown_get_text(menus05[3]),lang10::font(14),0,0,LV_COORD_MAX,LV_TEXT_FLAG_NONE);
        if(wide.x>140||string(lv_dropdown_get_text(menus05[3])).rfind("WWW",0)!=0)return 216;
        renameDevice(id05,"");devices.at(id05).alias.clear();render04();
        lv_obj_send_event(menus05[3],LV_EVENT_CLICKED,nullptr);lv_dropdown_open(menus05[3]);
        if(!menuOpen05()||!shot("events-device.bmp"))return 216;
        closeMenus05();
        eventTerm="Other device";render04();openClear05();if(total05||clearOpen05())return 217;
        eventDevice.clear();openClear05();if(clear05.count!=1||!clear05.device.empty())return 217;
        closeClear05();
        eventDevice=id05;eventTerm="Keep one";openClear05();
        if(clear05.count!=1||clear05.device!=id05||filters05().find(displayName(devices.at(id05)))==string::npos)return 217;
        closeClear05();
        eventTerm="";if(clearEvents("Other device","","All",0,newestEvent(),id05)!=0||clearEvents("Other device","","All",0,newestEvent(),target)!=1)return 217;
        eventDevice="removed";render04();if(!eventDevice.empty()||total05!=everything)return 217;
        choose(0,pick);
        lv_obj_send_event(menus05[1],LV_EVENT_CLICKED,nullptr);lv_dropdown_open(menus05[1]);
        auto kept=menus05[1];tickPower();
        if(!menuOpen05()||menus05[1]!=kept||!powerDirty||!shot("events-menu.bmp"))return 213;
        powerKey(esc);if(menuOpen05())return 213;
        tickPower();if(powerDirty)return 213;
        lv_dropdown_open(menus05[0]);
        lv_obj_send_event(lv_obj_get_child(eventBox,0),LV_EVENT_CLICKED,nullptr);
        if(menuOpen05()||openedEvent.empty())return 213;
        powerKey(esc);
        navigate04(8);render04();if(menus05[0]||menus05[2]||menuOpen05())return 213;
        navigate04(4);
        assignGroup(id05,old);groups[id05]=old;render04();
        if(eventGroup.size()&&old.group!="Lab/Events")return 214;
        eventGroup.clear();render04();
    }
    {
        // 專注輔助開啟時提示通知可能不會跳出，關閉桌面通知時不提示。
        auto hinted=[]{
            const string want=tr("Windows Focus assist is on, so notifications may not pop up. Press Win + A to see them.");
            for(uint32_t i=0;i<lv_obj_get_child_count(host04);i++){
                auto o=lv_obj_get_child(host04,i);
                if(lv_obj_check_type(o,&lv_label_class)&&want==lv_label_get_text(o))return true;
            }
            return false;
        };
        bool was=desktop05;
        quiet05=false;desktop05=true;render04();if(hinted())return 218;
        quiet05=true;render04();if(!hinted()||!shot("events-quiet.bmp"))return 218;
        desktop05=false;render04();if(hinted())return 218;
        quiet05=false;desktop05=was;render04();
    }
    // 依事件時間顯示、排序與篩選，與接收順序無關。沒有時間或無法辨識時使用接收時間。
    auto iso=[](long long ms,const char* zone,int shift=0){
        time_t t=time_t(ms/1000+shift);tm v=*gmtime(&t);char b[40];strftime(b,sizeof b,"%Y-%m-%dT%H:%M:%S",&v);return string(b)+zone;
    };
    auto now05=nowMs();
    pair<string,string> clocks[]={{"ten minutes",iso(now05-600000,"Z")},{"reset","1970-01-01T00:00:00Z"},{"two days",iso(now05-172800000,"Z")},
        {"missing",""},{"zone",iso(now05-7200000,"+08:00",28800)},{"unreadable","yesterday"},{"before 1970","0001-01-01T00:00:00Z"},{"old","1979-05-01T00:00:00Z"}};
    for(auto& c:clocks)saveNotice(id05,{"clock"+c.first,"clock"+c.first,"Warning","Clock "+c.first,"Log",c.second},now05);
    auto listed=[]{string s;for(auto& r:shownEvents)s+=r[5].substr(6)+"|";return s;};
    eventTerm="Clock ";age05=0;render04();
    if(listed()!="unreadable|missing|ten minutes|zone|two days|old|reset|before 1970|")return 135;
    auto shownTime=[](int i){return string(lv_label_get_text(lv_obj_get_child(lv_obj_get_child(eventBox,i),0)));};
    if(shownTime(1)!=dateText(now05/1000)||shownTime(2)!=dateText(now05/1000-600)||shownTime(3)!=dateText(now05/1000-7200)||shownTime(6).rfind("1970-01-01",0)!=0||shownTime(7).rfind("0001-01-01",0)!=0)return 136;
    openedEvent=shownEvents[7];render04();openedEvent.clear();
    age05=1;render04();if(listed()!="unreadable|missing|ten minutes|zone|"||total05!=4)return 137;
    age05=2;render04();if(listed()!="unreadable|missing|ten minutes|"||total05!=3)return 138;
    age05=0;
    eventTerm.clear();render04();
}
