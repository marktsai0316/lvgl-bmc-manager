auto id05=targets.front().uuid;
auto reader=devices.at(id05).events;
auto first05=reader(true,true);
if(!first05.stream||!first05.polled||accept05(id05,first05)!=1)return 55;
if(!deliverNotice(eventPayload("127.0.0.1:18441",first05.entries.front()),true))return 66;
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
        auto message=lv_obj_get_child(lv_obj_get_child(eventBox,i),4);
        string text=lv_label_get_text(message);
        if(text.rfind("Long entry",0)!=0||text.find('\n')!=string::npos||lv_obj_get_height(message)>22||lv_obj_get_width(message)!=560)return 121;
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
    eventTerm="Bar ";offset04=0;render04();
    if(!listBar::events||eventCount("Bar ","","All",0)!=40||range()!="1 - 9   /   40"||first(0)!="Bar 39.")return 126;
    listBar::move(5);
    if(offset04!=5||range()!="6 - 14   /   40"||first(0)!="Bar 34."||lv_obj_get_child_count(eventBox)!=9||!shot("events-scroll.bmp"))return 127;
    lv_obj_send_event(lv_obj_get_child(eventBox,2),LV_EVENT_CLICKED,nullptr);
    if(openedEvent.empty()||openedEvent[5]!="Bar 32.")return 128;
    powerKey(esc);
    lv_obj_send_event(lv_obj_get_child(lv_obj_get_child(eventBox,1),5),LV_EVENT_CLICKED,nullptr);
    draw();render04();
    if(offset04!=5||first(1)!="Bar 33."||shownEvents[1][6]!="1"||shownEvents[0][6]!="0"||!dash11::update112||!listBar::events)return 129;
    listBar::move(999);
    if(offset04!=31||range()!="32 - 40   /   40"||first(8)!="Bar 0.")return 130;
    saveNotice(id05,{"bar40","bar40","Warning","Bar 40.","Log","2026-01-02T00:00:00Z"},t05);
    listBar::held=true;powerDirty=true;tickPower();if(total05!=40)return 131;
    listBar::held=false;tickPower();if(total05!=41||offset04!=31)return 132;
    eventTerm="Bar 3";powerDirty=true;render04();if(offset04!=2||range()!="3 - 11   /   11")return 133;
    navigate04(3);render04();if(listBar::events)return 134;
    navigate04(4);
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
